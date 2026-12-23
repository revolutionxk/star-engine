#include "star/scripting/script_host.hpp"

#include <unordered_map>
#include <utility>

#include <nlohmann/json.hpp>

#include "dotnet_runtime.hpp"
#include "managed_functions.hpp"
#include "native_functions.hpp"
#include "star/animation/animation_system.hpp"
#include "star/core/logger.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/ecs/dynamic_component.hpp"
#include "star/resources/source/asset_id.hpp"
#include "star/scene/scene.hpp"

namespace star::scripting {
    using reflection::TypeId;

    using Connect = i32(const NativeFunctions* native, i32 native_size, ManagedFunctions* managed, i32 managed_size);

    using Compile = i32(const char* request, i32 size, void* problems, void* code, void* symbols, Receive* receive_text,
                        Receive* receive_bytes);

    struct WaitingScript {
        u64 entity{0};
        TypeId type;
    };

    struct ScriptHost::Impl : std::enable_shared_from_this<Impl> {
        DotnetRuntime runtime;
        NativeFunctions native{native_functions()};
        ManagedFunctions managed;
        ScriptServices services;
        ScriptRequests requests;
        std::vector<TypeId> types;
        std::vector<TypeId> scripts;
        std::vector<TypeId> drawers;
        std::vector<WaitingScript> waiting;
        std::unordered_map<TypeId, nlohmann::json> mirrored;
        u64 mirrored_entity{0};
        f32 time{0.0f};
        f32 fixed_time{0.0f};
        bool is_running{false};
        bool is_reloading{false};

        [[nodiscard]] bool is_playing(const ecs::Entity& entity) const {
            return is_running && !is_reloading && services.scene->world().owns(entity);
        }

        void register_types(const nlohmann::json& described);
        void start_waiting();
        void mirror(const ecs::Entity& entity, TypeId type);
        [[nodiscard]] ecs::DynamicEvents events();
    };

    static void receive_text(void* context, const char* text, const i32 size) {
        static_cast<std::string*>(context)->assign(text, static_cast<std::size_t>(size));
    }

    static void receive_bytes(void* context, const char* bytes, const i32 size) {
        static_cast<std::vector<u8>*>(context)->assign(bytes, bytes + size);
    }

    static std::string to_utf8(const std::filesystem::path& path) {
        const auto text = path.generic_u8string();
        return {text.begin(), text.end()};
    }

    std::string_view describe(const ScriptError error) {
        switch (error) {
            case ScriptError::RuntimeMissing:
                return ".NET is not installed";
            case ScriptError::RuntimeFailed:
                return ".NET could not start";
            case ScriptError::EngineMissing:
                return "the C# side of the engine is missing";
            case ScriptError::CodeRejected:
                return "the code of the game could not be loaded";
        }
        return "unknown error";
    }

    static const ecs::ValueType* value_type_of(const std::string& kind) {
        using ecs::ValueType;
        static const std::unordered_map<std::string, const ValueType*> types{
            {"bool", &ValueType::of<bool>()},
            {"int", &ValueType::of<i32>()},
            {"uint", &ValueType::of<u32>()},
            {"float", &ValueType::of<f32>()},
            {"double", &ValueType::of<f64>()},
            {"text", &ValueType::of<std::string>()},
            {"entity", &ValueType::of<std::string>()},
            {"prefab_id", &ValueType::of<resources::PrefabKey>()},
            {"prefab", &ValueType::of<resources::PrefabRef>()},
            {"sound", &ValueType::of<resources::SoundRef>()},
            {"vector3", &ValueType::of<Vector3>()},
            {"color", &ValueType::of<PackedVector4>()},
            {"rotation", &ValueType::of<Quaternion>()},
            {"enum", &ValueType::of<i32>()},
            {"vector2", &ValueType::of<Vector2>()},
            {"vector4", &ValueType::of<PackedVector4>()},
            {"long", &ValueType::of<i64>()},
            {"ulong", &ValueType::of<u64>()},
            {"short", &ValueType::of<i16>()},
            {"ushort", &ValueType::of<u16>()},
            {"byte", &ValueType::of<u8>()},
            {"sbyte", &ValueType::of<i8>()},
        };
        const auto it = types.find(kind);
        return it != types.end() ? it->second : nullptr;
    }

    static ecs::DynamicField field_from(const nlohmann::json& described) {
        namespace attr = reflection::attr;
        auto& registry = reflection::TypeRegistry::instance();
        const auto kind = described.at("kind").get<std::string>();
        ecs::DynamicField field{
            .key = described.at("name").get<std::string>(),
            .label = described.at("label").get<std::string>(),
            .type = value_type_of(kind),
            .initial = described.at("value"),
            .options = described.value("options", std::vector<std::string>{}),
            .offset = described.value("offset", std::size_t{0}),
            .is_saved = described.value("is_saved", true),
        };
        if (!field.is_saved)
            field.attributes.push_back(reflection::AnyAttr::from(attr::HideInEditor{}));
        if (kind == "color")
            field.attributes.push_back(reflection::AnyAttr::from(attr::Color{}));
        if (kind == "entity")
            field.attributes.push_back(reflection::AnyAttr::from(attr::EntityPath{}));
        if (const auto tip = described.value("tip", std::string{}); !tip.empty())
            field.attributes.push_back(reflection::AnyAttr::from(attr::Tooltip{registry.keep(tip)}));
        if (const auto group = described.value("group", std::string{}); !group.empty())
            field.attributes.push_back(reflection::AnyAttr::from(attr::Group{registry.keep(group)}));
        if (const auto range = described.find("range"); range != described.end())
            field.attributes.push_back(reflection::AnyAttr::from(attr::Range{range->at(0), range->at(1)}));
        if (const auto step = described.find("step"); step != described.end())
            field.attributes.push_back(reflection::AnyAttr::from(attr::Speed{step->get<f32>()}));
        return field;
    }

    ecs::DynamicEvents ScriptHost::Impl::events() {
        return {
            .on_add =
                [host = weak_from_this()](const ecs::Entity& entity, const TypeId type) {
                    const auto self = host.lock();
                    if (self && self->is_playing(entity) && self->requests.type_being_added != type)
                        self->waiting.push_back({entity.id(), type});
                },
            .on_remove =
                [host = weak_from_this()](const ecs::Entity& entity, const TypeId type) {
                    const auto self = host.lock();
                    if (self && self->is_playing(entity))
                        self->managed.destroy(entity.id(), type.value());
                },
        };
    }

    void ScriptHost::Impl::register_types(const nlohmann::json& described) {
        const auto& registry = reflection::TypeRegistry::instance();
        for (const auto& script : described) {
            ecs::DynamicComponent component{.name = script.at("name").get<std::string>()};
            const TypeId id{component.name};
            if (registry.find(id)) {
                STAR_LOG_ERROR(LogCategory::Scripting, "The script {} needs another name, the engine uses this one",
                               component.name);
                continue;
            }
            for (const auto& field : script.at("fields"))
                component.fields.push_back(field_from(field));
            types.push_back(id);
            if (const auto memory = script.find("memory"); memory != script.end()) {
                component.memory = {.initial = memory->get<std::vector<u8>>(), .alignment = script.at("alignment")};
                ecs::register_dynamic_component(component);
            } else {
                ecs::register_dynamic_component(component, events());
                scripts.push_back(id);
                if (script.value("has_gizmos", false))
                    drawers.push_back(id);
            }
        }
    }

    void ScriptHost::Impl::start_waiting() {
        const auto& registry = reflection::TypeRegistry::instance();
        for (const auto& [id, type] : std::exchange(waiting, {})) {
            const auto entity = services.scene->world().entity(id);
            const auto* info = registry.find(type);
            const auto* storage = registry.extension<ecs::EcsComponentInfo>(type);
            if (!services.scene->world().is_alive(id) || !info || !storage || !storage->has(entity))
                continue;
            const auto values = storage->serialize(entity, {*services.resources}).dump();
            managed.create(id, type.value(), values.data(), static_cast<i32>(values.size()));
        }
    }

    ScriptHost::ScriptHost(std::shared_ptr<Impl> impl) : m_impl(std::move(impl)) {}

    ScriptHost::~ScriptHost() {
        end();
        for (const auto type : m_impl->types)
            ecs::unregister_dynamic_component(type);
    }

    Result<std::unique_ptr<ScriptHost>, ScriptError> ScriptHost::start(const ScriptFolders& folders) {
        auto runtime = DotnetRuntime::start(folders);
        if (!runtime)
            return std::unexpected(runtime.error());

        auto impl = std::make_shared<Impl>();
        impl->runtime = std::move(*runtime);
        set_native_context({}, impl->requests);
        const auto connect =
            reinterpret_cast<Connect*>(impl->runtime.find("Star.Engine", "Star.Runtime.Bridge", "Connect"));
        if (!connect || connect(&impl->native, sizeof(impl->native), &impl->managed, sizeof(impl->managed)) != 0)
            return fail(ScriptError::EngineMissing, folders.managed.string(), "it does not match this engine");
        return std::unique_ptr<ScriptHost>{new ScriptHost{std::move(impl)}};
    }

    CompiledCode ScriptHost::compile(const CodeSources& sources) const {
        CompiledCode game;
        const auto run =
            reinterpret_cast<Compile*>(m_impl->runtime.find("Star.Compiler", "Star.Compiler.Bridge", "Compile"));
        if (!run) {
            game.problems.push_back({.message = "The C# compiler is missing", .is_error = true});
            return game;
        }

        const auto in_utf8 = [](const std::vector<std::filesystem::path>& paths) {
            std::vector<std::string> names;
            for (const auto& path : paths)
                names.push_back(to_utf8(path));
            return names;
        };
        const auto request =
            nlohmann::json{
                {"name", sources.name},
                {"root", to_utf8(sources.root)},
                {"files", in_utf8(sources.files)},
                {"references", {to_utf8(m_impl->runtime.folder() / "Star.Engine.dll")}},
                {"generators", in_utf8(sources.generators)},
                {"razor", in_utf8(sources.razor)},
                {"isRelease", sources.is_release},
            }
                .dump();
        std::string problems;
        run(request.data(), static_cast<i32>(request.size()), &problems, &game.code, &game.symbols, &receive_text,
            &receive_bytes);
        for (const auto& problem : nlohmann::json::parse(problems))
            game.problems.push_back({.file = problem.at("file"),
                                     .line = problem.at("line"),
                                     .column = problem.at("column"),
                                     .code = problem.at("code"),
                                     .message = problem.at("message"),
                                     .is_error = problem.at("isError")});
        return game;
    }

    Result<void, ScriptError> ScriptHost::load(const CompiledCode& game, const std::span<ecs::World* const> worlds,
                                               resources::ResourceManager& resources) {
        read_styles_again();
        std::string answer;
        const i32 result =
            m_impl->managed.load_code(game.code.data(), static_cast<i32>(game.code.size()), game.symbols.data(),
                                      static_cast<i32>(game.symbols.size()), &answer, &receive_text);
        if (result != 0)
            return fail(ScriptError::CodeRejected, {}, answer);

        m_impl->is_reloading = true;
        m_impl->mirrored.clear();
        forget_queries();
        for (const auto type : m_impl->types) {
            for (auto* world : worlds)
                ecs::keep_as_unknown(*world, type);
            ecs::unregister_dynamic_component(type);
        }
        m_impl->types.clear();
        m_impl->scripts.clear();
        m_impl->drawers.clear();
        m_impl->register_types(nlohmann::json::parse(answer));
        ecs::ReadContext reading{resources};
        for (auto* world : worlds)
            ecs::bring_back_known(*world, reading);
        for (const auto& problem : reading.problems)
            STAR_LOG_WARN(LogCategory::Scripting, "{}", problem);
        m_impl->is_reloading = false;
        STAR_LOG_INFO(LogCategory::Scripting, "Loaded {} scripts", m_impl->types.size());
        return {};
    }

    void ScriptHost::read_styles_again() {
        read_screen_styles_again();
    }

    void ScriptHost::begin(const ScriptServices& services) {
        leave_scene();
        m_impl->services = services;
        m_impl->requests = {.start_scripts = [impl = m_impl.get()] { impl->start_waiting(); }};
        m_impl->time = m_impl->fixed_time = 0.0f;
        set_native_context(services, m_impl->requests);
        show_screens_on(services.screens);
        m_impl->managed.begin();
        m_impl->is_running = true;

        const auto& registry = reflection::TypeRegistry::instance();
        const auto visit = [&](const auto& self, const ecs::Entity& parent) -> void {
            for (const auto& child : parent.children()) {
                for (const auto type : m_impl->scripts)
                    if (registry.extension<ecs::EcsComponentInfo>(type)->has(child))
                        m_impl->waiting.push_back({child.id(), type});
                self(self, child);
            }
        };
        visit(visit, services.scene->root());
        m_impl->start_waiting();
    }

    void ScriptHost::end() {
        leave_scene();
        m_impl->managed.end_loading();
        show_screens_on(nullptr);
    }

    LoadingLook ScriptHost::continue_loading(const LoadingNews& news) {
        if (!m_impl->is_running)
            return {};
        tell_screens(m_impl->managed.tell_screen);
        if (news.is_settling)
            m_impl->start_waiting();
        const auto told =
            nlohmann::json{{"title", news.title},       {"read", news.read},       {"read_share", news.read_share},
                           {"seconds", news.seconds},   {"delta", news.delta},     {"is_settling", news.is_settling},
                           {"is_ready", news.is_ready}, {"is_open", news.is_open}, {"is_leaving", news.is_leaving}}
                .dump();
        std::string answer;
        m_impl->managed.continue_loading(told.data(), static_cast<i32>(told.size()), &answer, &receive_text);
        if (answer.empty())
            return {};
        const auto look = nlohmann::json::parse(answer);
        return {.title = look.at("title"),
                .subtitle = look.at("subtitle"),
                .background = look.at("background"),
                .progress = look.at("progress"),
                .seconds_to_leave = look.at("seconds_to_leave"),
                .steps_left = look.at("steps_left"),
                .is_own_screen = look.at("is_own_screen"),
                .can_leave = look.at("can_leave")};
    }

    void ScriptHost::end_loading() {
        m_impl->managed.end_loading();
    }

    void ScriptHost::leave_scene() {
        if (!m_impl->is_running)
            return;
        m_impl->managed.end();
        forget_queries();
        m_impl->is_running = false;
        m_impl->waiting.clear();
        m_impl->mirrored.clear();
        m_impl->services = {};
        set_native_context({}, m_impl->requests);
    }

    void ScriptHost::update(const f32 delta_time) {
        if (!m_impl->is_running)
            return;
        m_impl->time += delta_time;
        tell_screens(m_impl->managed.tell_screen);
        m_impl->start_waiting();
        m_impl->managed.update(delta_time, m_impl->time);
    }

    void ScriptHost::fixed_update(const f32 fixed_dt) {
        if (!m_impl->is_running)
            return;
        m_impl->start_waiting();
        m_impl->fixed_time += fixed_dt;
        m_impl->managed.fixed_update(fixed_dt, m_impl->fixed_time);
    }

    void ScriptHost::send(const std::span<const physics::Contact> contacts) {
        if (!m_impl->is_running || contacts.empty())
            return;
        std::vector<ScriptContact> seen;
        seen.reserve(contacts.size() * 2);
        for (const auto& contact : contacts) {
            const auto from = [&](const u64 entity, const u64 other, const f32 side) {
                return ScriptContact{.entity = entity,
                                     .other = other,
                                     .point = contact.point,
                                     .normal = contact.normal * side,
                                     .speed = contact.speed,
                                     .has_begun = contact.has_begun,
                                     .is_trigger = contact.is_trigger};
            };
            seen.push_back(from(contact.first, contact.second, -1.0f));
            seen.push_back(from(contact.second, contact.first, 1.0f));
        }
        m_impl->managed.touch(seen.data(), static_cast<i32>(seen.size()));
    }

    void ScriptHost::send(const std::span<const animation::AnimationEvent> events) {
        if (!m_impl->is_running)
            return;
        for (const auto& [entity, name] : events)
            m_impl->managed.hear_animation(entity.id(), name.data(), static_cast<i32>(name.size()));
    }

    void ScriptHost::send_broken_joints(const std::vector<ecs::Entity>& joints) {
        if (!m_impl->is_running)
            return;
        for (const auto& entity : joints)
            m_impl->managed.break_joint(entity.id());
    }

    void ScriptHost::draw_gizmos(const std::span<const ecs::Entity> entities, const ScriptServices& services) {
        if (m_impl->drawers.empty() || entities.empty())
            return;
        const auto& registry = reflection::TypeRegistry::instance();
        set_native_context(services, m_impl->requests);
        for (const auto& entity : entities)
            for (const auto type : m_impl->drawers) {
                const auto* storage = registry.extension<ecs::EcsComponentInfo>(type);
                if (!storage->has(entity))
                    continue;
                const auto values = storage->serialize(entity, {*services.resources}).dump();
                m_impl->managed.draw_gizmos(entity.id(), type.value(), values.data(), static_cast<i32>(values.size()));
            }
        set_native_context(m_impl->services, m_impl->requests);
    }

    void ScriptHost::listen_to(const GameInput& input) {
        m_impl->services.input = input;
        set_native_context(m_impl->services, m_impl->requests);
    }

    void ScriptHost::Impl::mirror(const ecs::Entity& entity, const TypeId type) {
        const auto& registry = reflection::TypeRegistry::instance();
        const auto* storage = registry.extension<ecs::EcsComponentInfo>(type);
        const auto* info = registry.find(type);
        if (!storage || !info || storage->is_empty || !storage->has(entity))
            return;
        const auto read_storage = [&] {
            return std::any_cast<ecs::DynamicValues>(info->clone(storage->data(entity))).values;
        };

        const auto shown = read_storage();
        if (const auto last = mirrored.find(type); last != mirrored.end() && last->second != shown) {
            auto edited = nlohmann::json::object();
            for (const auto& [key, value] : shown.items())
                if (!last->second.contains(key) || last->second.at(key) != value)
                    edited[key] = value;
            const auto text = edited.dump();
            managed.set_values(entity.id(), type.value(), text.data(), static_cast<i32>(text.size()));
        }

        std::string live;
        managed.values(entity.id(), type.value(), &live, &receive_text);
        if (live.empty())
            return;
        ecs::ReadContext context{*services.resources};
        storage->deserialize(entity, nlohmann::json::parse(live), context);
        mirrored[type] = read_storage();
    }

    void ScriptHost::mirror(const ecs::Entity& entity) {
        if (!m_impl->is_running)
            return;
        if (std::exchange(m_impl->mirrored_entity, entity.id()) != entity.id())
            m_impl->mirrored.clear();
        for (const auto type : m_impl->scripts)
            m_impl->mirror(entity, type);
    }

    const std::vector<TypeId>& ScriptHost::types() const noexcept {
        return m_impl->types;
    }

    bool ScriptHost::is_running() const noexcept {
        return m_impl->is_running;
    }

    SceneRequest ScriptHost::take_requested_scene() {
        return std::exchange(m_impl->requests.scene, {});
    }

    bool ScriptHost::locks_mouse() const noexcept {
        return m_impl->is_running && m_impl->requests.locks_mouse;
    }

    bool ScriptHost::wants_to_quit() const noexcept {
        return m_impl->requests.wants_to_quit;
    }
} // namespace star::scripting
