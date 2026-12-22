#include <memory>

#include <catch2/catch_test_macros.hpp>

#include "core/commands/command_stack.hpp"
#include "core/commands/entity_commands.hpp"
#include "helpers/approx.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"

using namespace star;
using namespace star::editor;

TEST_CASE("SetComponentCommand applies and reverts a component", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    auto entity = world.create("Subject");
    entity.set<components::Transform>({});

    components::Transform before;
    before.position = {0.0f, 0.0f, 0.0f};
    components::Transform after;
    after.position = {7.0f, 8.0f, 9.0f};

    SetComponentCommand command{entity, reflection::id_of<components::Transform>(), std::any{before}, std::any{after},
                                "Move"};

    command.execute();
    REQUIRE(entity.get<components::Transform>()->position.x == 7.0f);

    command.undo();
    REQUIRE(entity.get<components::Transform>()->position.x == 0.0f);

    REQUIRE(command.label() == "Move");
    REQUIRE(command.is_valid());
}

TEST_CASE("SetComponentCommand is invalid once the entity dies", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    auto entity = world.create();
    entity.set<components::Transform>({});

    SetComponentCommand command{entity, reflection::id_of<components::Transform>(), std::any{components::Transform{}},
                                std::any{components::Transform{}}, "Move"};

    entity.destroy();
    REQUIRE_FALSE(command.is_valid());
}

TEST_CASE("SetComponentCommand adds the component when the entity lacks it", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    auto entity = world.create();

    components::Transform before;
    components::Transform after;
    after.position = {1.0f, 2.0f, 3.0f};

    SetComponentCommand command{entity, reflection::id_of<components::Transform>(), std::any{before}, std::any{after},
                                "Add"};

    command.execute();

    REQUIRE(entity.has<components::Transform>());
    REQUIRE(entity.get<components::Transform>()->position.x == 1.0f);
    REQUIRE(entity.get<components::Transform>()->position.y == 2.0f);
    REQUIRE(entity.get<components::Transform>()->position.z == 3.0f);
}

TEST_CASE("clone_component returns an empty box for a missing component", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    const auto entity = world.create();
    const std::any boxed = clone_component(entity, reflection::id_of<components::Transform>());
    REQUIRE_FALSE(boxed.has_value());
}

TEST_CASE("AddComponentCommand adds and removes", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    auto entity = world.create();
    const auto type = reflection::id_of<components::Transform>();

    AddComponentCommand command{entity, type, "Add Transform"};

    command.execute();
    REQUIRE(entity.has<components::Transform>());

    command.undo();
    REQUIRE_FALSE(entity.has<components::Transform>());
}

TEST_CASE("RemoveComponentCommand restores the component values", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    auto entity = world.create();
    components::Transform transform;
    transform.position = {3.0f, 0.0f, 0.0f};
    entity.set<components::Transform>(transform);

    const auto type = reflection::id_of<components::Transform>();
    RemoveComponentCommand command{entity, type, "Remove Transform"};

    command.execute();
    REQUIRE_FALSE(entity.has<components::Transform>());

    command.undo();
    REQUIRE(entity.has<components::Transform>());
    REQUIRE(entity.get<components::Transform>()->position.x == 3.0f);
}

TEST_CASE("A destroyed entity comes back under the same id", "[editor][commands]") {
    ecs::World world;

    const auto churn = world.create();
    const u64 churn_id = churn.id();
    churn.destroy();

    const auto entity = world.create("Subject");
    const u64 id = entity.id();
    REQUIRE(ecs_strip_generation(id) == ecs_strip_generation(churn_id));
    REQUIRE(id != ecs_strip_generation(id));

    entity.destroy();
    REQUIRE_FALSE(world.entity(id).is_valid());

    const auto revived = world.revive(id);
    REQUIRE(revived.is_valid());
    REQUIRE(revived.id() == id);
}

TEST_CASE("DestroyEntityCommand restores id, name, parent and components", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    const auto parent = world.create("Parent");

    const auto churn = world.create();
    churn.destroy();

    auto entity = world.create("Child");
    entity.child_of(parent);
    components::Transform transform;
    transform.position = {5.0f, 0.0f, 0.0f};
    entity.set<components::Transform>(transform);

    const u64 id = entity.id();
    REQUIRE(id != ecs_strip_generation(id));
    DestroyEntityCommand command{world, entity, "Delete Child"};

    command.execute();
    REQUIRE_FALSE(world.entity(id).is_valid());

    command.undo();
    const auto restored = world.entity(id);
    REQUIRE(restored.is_valid());
    REQUIRE(restored.id() == id);
    REQUIRE(restored.name() == "Child");
    REQUIRE(restored.parent() == parent);
    REQUIRE(restored.get<components::Transform>()->position.x == 5.0f);
}

TEST_CASE("DestroyEntityCommand restores an entire subtree", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    const auto root = world.create("Root");

    auto parent = world.create("Parent");
    parent.child_of(root);

    auto child_a = world.create("ChildA");
    child_a.child_of(parent);
    components::Transform child_transform;
    child_transform.position = {1.0f, 2.0f, 3.0f};
    child_a.set<components::Transform>(child_transform);

    auto child_b = world.create("ChildB");
    child_b.child_of(parent);

    auto grandchild = world.create("Grandchild");
    grandchild.child_of(child_a);
    components::Transform grandchild_transform;
    grandchild_transform.position = {4.0f, 5.0f, 6.0f};
    grandchild.set<components::Transform>(grandchild_transform);

    const u64 parent_id = parent.id();
    const u64 child_a_id = child_a.id();
    const u64 child_b_id = child_b.id();
    const u64 grandchild_id = grandchild.id();

    DestroyEntityCommand command{world, parent, "Delete Parent"};

    command.execute();
    REQUIRE_FALSE(world.entity(parent_id).is_valid());
    REQUIRE_FALSE(world.entity(child_a_id).is_valid());
    REQUIRE_FALSE(world.entity(child_b_id).is_valid());
    REQUIRE_FALSE(world.entity(grandchild_id).is_valid());

    REQUIRE(command.is_valid());
    command.undo();

    const auto restored_parent = world.entity(parent_id);
    const auto restored_a = world.entity(child_a_id);
    const auto restored_b = world.entity(child_b_id);
    const auto restored_grandchild = world.entity(grandchild_id);

    REQUIRE(restored_parent.is_valid());
    REQUIRE(restored_a.is_valid());
    REQUIRE(restored_b.is_valid());
    REQUIRE(restored_grandchild.is_valid());

    REQUIRE(restored_parent.name() == "Parent");
    REQUIRE(restored_a.name() == "ChildA");
    REQUIRE(restored_b.name() == "ChildB");
    REQUIRE(restored_grandchild.name() == "Grandchild");

    REQUIRE(restored_parent.parent() == root);
    REQUIRE(restored_a.parent() == restored_parent);
    REQUIRE(restored_b.parent() == restored_parent);
    REQUIRE(restored_grandchild.parent() == restored_a);

    REQUIRE(restored_a.get<components::Transform>()->position.x == 1.0f);
    REQUIRE(restored_a.get<components::Transform>()->position.y == 2.0f);
    REQUIRE(restored_grandchild.get<components::Transform>()->position.x == 4.0f);
    REQUIRE(restored_grandchild.get<components::Transform>()->position.z == 6.0f);
}

TEST_CASE("DestroyEntityCommand refuses to revive a reused index", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    auto entity = world.create("Subject");
    entity.set<components::Transform>({});
    const u64 id = entity.id();

    DestroyEntityCommand command{world, entity, "Delete Subject"};
    command.execute();
    REQUIRE_FALSE(world.entity(id).is_valid());

    const auto squatter = world.create("Squatter");
    REQUIRE(ecs_strip_generation(squatter.id()) == ecs_strip_generation(id));
    REQUIRE(squatter.id() != id);

    REQUIRE_FALSE(command.is_valid());

    command.undo();
    REQUIRE(world.entity(squatter.id()).is_valid());
    REQUIRE(squatter.name() == "Squatter");
    REQUIRE_FALSE(world.entity(id).is_valid());
}

TEST_CASE("CommandStack clears rather than reviving a reused index", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    auto entity = world.create("Subject");
    entity.set<components::Transform>({});

    CommandStack stack;
    stack.push(std::make_unique<DestroyEntityCommand>(world, entity, "Delete Subject"));
    REQUIRE(stack.can_undo());

    const auto squatter = world.create("Squatter");
    REQUIRE(squatter.is_valid());

    stack.undo();
    REQUIRE_FALSE(stack.can_undo());
    REQUIRE_FALSE(stack.can_redo());
    REQUIRE(squatter.is_valid());
}

TEST_CASE("DestroyEntityCommand reports invalid when the recorded parent has died", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    auto parent = world.create("Parent");
    auto child = world.create("Child");
    child.child_of(parent);
    child.set<components::Transform>({});

    const u64 child_id = child.id();

    DestroyEntityCommand command{world, child, "Delete Child"};
    command.execute();
    REQUIRE_FALSE(world.entity(child_id).is_valid());

    parent.destroy();

    REQUIRE_FALSE(command.is_valid());
    command.undo();

    const auto restored = world.entity(child_id);
    REQUIRE(restored.is_valid());
    REQUIRE_FALSE(restored.parent());
}

TEST_CASE("DestroyEntityCommand restores tag components", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();
    ecs::register_component<components::PrimaryCamera>(ecs::RegistrationFlags::Hidden);

    auto entity = world.create("Camera");
    entity.set<components::Transform>({});
    entity.add<components::PrimaryCamera>();

    const u64 id = entity.id();
    DestroyEntityCommand command{world, entity, "Delete Camera"};

    command.execute();
    REQUIRE_FALSE(world.entity(id).is_valid());

    command.undo();
    const auto restored = world.entity(id);
    REQUIRE(restored.is_valid());
    REQUIRE(restored.has<components::PrimaryCamera>());
    REQUIRE(restored.has<components::Transform>());
}

TEST_CASE("RemoveComponentCommand restores a tag without wiping the stack", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::PrimaryCamera>(ecs::RegistrationFlags::Hidden);

    auto entity = world.create("Camera");
    entity.add<components::PrimaryCamera>();

    const auto type = reflection::id_of<components::PrimaryCamera>();
    CommandStack stack;
    stack.push(std::make_unique<RemoveComponentCommand>(entity, type, "PrimaryCamera"));
    REQUIRE_FALSE(entity.has<components::PrimaryCamera>());

    stack.undo();
    REQUIRE(entity.has<components::PrimaryCamera>());
    REQUIRE(stack.can_redo());
    REQUIRE_FALSE(stack.can_undo());

    stack.redo();
    REQUIRE_FALSE(entity.has<components::PrimaryCamera>());
    REQUIRE(stack.can_undo());
}

TEST_CASE("CreateEntityCommand creates and removes the same id", "[editor][commands]") {
    ecs::World world;

    const auto parent = world.create("Parent");
    CreateEntityCommand command{world, "Fresh", parent, "Create Entity"};

    command.execute();
    const u64 id = command.created().id();
    REQUIRE(world.entity(id).is_valid());

    command.undo();
    REQUIRE_FALSE(world.entity(id).is_valid());

    command.execute();
    REQUIRE(world.entity(id).is_valid());
    REQUIRE(command.created().id() == id);
}

TEST_CASE("CreateEntityCommand uniquifies a name already used in the scope", "[editor][commands]") {
    ecs::World world;

    const auto parent = world.create("Parent");

    CreateEntityCommand first{world, "Camera", parent, "Create Camera"};
    CreateEntityCommand second{world, "Camera", parent, "Create Camera"};

    first.execute();
    second.execute();

    REQUIRE(first.created().id() != second.created().id());
    REQUIRE(first.created().name() == "Camera");
    REQUIRE(second.created().name() == "Camera (1)");
}

TEST_CASE("CreateEntityCommand never adopts a pre-existing entity", "[editor][commands]") {
    ecs::World world;

    const auto parent = world.create("Parent");
    const auto existing = world.create("Camera");
    existing.child_of(parent);
    const u64 existing_id = existing.id();

    CreateEntityCommand command{world, "Camera", parent, "Create Camera"};
    command.execute();
    REQUIRE(command.created().id() != existing_id);

    command.undo();
    REQUIRE(world.entity(existing_id).is_valid());
    REQUIRE(world.entity(existing_id).name() == "Camera");
    REQUIRE_FALSE(command.created().is_valid());
}

TEST_CASE("CreateEntityCommand is invalid once its index is reused", "[editor][commands]") {
    ecs::World world;

    const auto parent = world.create("Parent");
    CreateEntityCommand command{world, "Fresh", parent, "Create Entity"};

    command.execute();
    const u64 id = command.created().id();
    REQUIRE(command.is_valid());

    command.undo();
    const auto squatter = world.create("Squatter");
    REQUIRE(ecs_strip_generation(squatter.id()) == ecs_strip_generation(id));

    REQUIRE_FALSE(command.is_valid());

    command.execute();
    REQUIRE(world.entity(squatter.id()).is_valid());
    REQUIRE(squatter.name() == "Squatter");
    REQUIRE(command.created().id() != squatter.id());
}

TEST_CASE("ReparentCommand moves the entity and puts it back", "[editor][commands]") {
    ecs::World world;

    const auto first = world.create("First");
    const auto second = world.create("Second");
    auto entity = world.create("Child");
    entity.child_of(first);

    ReparentCommand command{entity, second, "Reparent"};

    command.execute();
    REQUIRE(entity.parent() == second);

    command.undo();
    REQUIRE(entity.parent() == first);
}

TEST_CASE("ReparentCommand moves an entity to no parent and back", "[editor][commands]") {
    ecs::World world;

    const auto first = world.create("First");
    auto entity = world.create("Child");
    entity.child_of(first);

    ReparentCommand command{entity, ecs::Entity{}, "Reparent"};

    command.execute();
    REQUIRE_FALSE(entity.parent());

    command.undo();
    REQUIRE(entity.parent() == first);
}

TEST_CASE("ReparentCommand adopts a root entity and releases it", "[editor][commands]") {
    ecs::World world;

    const auto first = world.create("First");
    auto entity = world.create("Child");

    ReparentCommand command{entity, first, "Reparent"};

    command.execute();
    REQUIRE(entity.parent() == first);

    command.undo();
    REQUIRE_FALSE(entity.parent());
}

TEST_CASE("ReparentCommand survives a name clash and restores the original name", "[editor][commands]") {
    ecs::World world;

    const auto first = world.create("First");
    const auto second = world.create("Second");
    world.create("Child").child_of(second);
    auto entity = world.create("Child");
    entity.child_of(first);

    ReparentCommand command{entity, second, "Reparent"};

    command.execute();
    REQUIRE(entity.parent() == second);
    REQUIRE(entity.name() == "Child (1)");

    command.undo();
    REQUIRE(entity.parent() == first);
    REQUIRE(entity.name() == "Child");
}

TEST_CASE("ReparentCommand keeps the entity where it is in the world", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();

    const auto parent = world.create("Parent").set<components::Transform>(
        {.position = {0.0f, 8.0f, 0.0f}, .rotation = Quaternion::from_euler(0.4f, 0.7f, 0.0f), .scale = {2, 2, 2}});
    auto entity = world.create("Child").set<components::Transform>({.position = {2.5f, 0.0f, -3.0f}});

    ReparentCommand command{entity, parent, "Reparent"};

    command.execute();
    const auto moved = ecs::world_position(entity);
    REQUIRE(entity.parent() == parent);
    CHECK(moved.x == test::approx(2.5f, 1e-4f));
    CHECK(moved.y == test::approx(0.0f, 1e-4f));
    CHECK(moved.z == test::approx(-3.0f, 1e-4f));
    CHECK(entity.get<components::Transform>()->scale.x == test::approx(0.5f, 1e-4f));

    command.undo();
    CHECK(entity.get<components::Transform>()->position == Vector3{2.5f, 0.0f, -3.0f});
    CHECK(entity.get<components::Transform>()->scale == Vector3{1.0f, 1.0f, 1.0f});
}

TEST_CASE("RenameEntityCommand renames and reverts", "[editor][commands]") {
    ecs::World world;
    auto entity = world.create("Before");

    RenameEntityCommand command{entity, "After", "Rename"};

    command.execute();
    REQUIRE(entity.name() == "After");

    command.undo();
    REQUIRE(entity.name() == "Before");
}

TEST_CASE("CreateEntityCommand gives the entity its initial components on every redo", "[editor][commands]") {
    ecs::World world;
    ecs::register_component<components::Transform>();
    ecs::register_component<components::Camera>();

    components::Transform transform;
    transform.position = {0.0f, 2.0f, 5.0f};
    CreateEntityCommand command{world,
                                "Camera",
                                ecs::Entity{},
                                "Create Camera",
                                {{reflection::id_of<components::Transform>(), transform},
                                 {reflection::id_of<components::Camera>(), components::Camera{.fov_y = 70.0f}}}};

    for (int i = 0; i < 2; ++i) {
        command.execute();
        const auto entity = command.created();
        REQUIRE(entity.has<components::Transform>());
        REQUIRE(entity.has<components::Camera>());
        REQUIRE(entity.get<components::Transform>()->position.z == 5.0f);
        REQUIRE(entity.get<components::Camera>()->fov_y == 70.0f);
        command.undo();
    }
}
