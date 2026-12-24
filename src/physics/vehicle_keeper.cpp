#include "star/physics/vehicle_keeper.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>

#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/components/vehicle.hpp"

namespace star::physics {
    constexpr f32 TURNING_BACK = 0.8f;

    static void collect_wheels(const ecs::Entity& entity, std::vector<ecs::Entity>& found) {
        for (const auto& child : entity.children()) {
            if (child.has<components::Wheel>() && child.has<components::Transform>())
                found.push_back(child);
            collect_wheels(child, found);
        }
    }

    void VehicleKeeper::hold(const ecs::Entity& entity, const BodyHandle body) {
        const auto [entry, is_new] = m_held.try_emplace(entity.id());
        auto& held = entry->second;
        held.is_present = true;

        std::vector<ecs::Entity> wheels;
        collect_wheels(entity, wheels);
        const auto back = ecs::world_rotation(entity).inverse();
        const auto origin = ecs::world_position(entity);
        std::vector<Rolling> rolling;
        for (const auto& wheel : wheels) {
            const auto known = std::ranges::find(held.wheels, wheel.id(), &Rolling::entity);
            if (known != held.wheels.end()) {
                rolling.push_back(*known);
                continue;
            }
            const Place rest{back * (ecs::world_position(wheel) - origin), back * ecs::world_rotation(wheel)};
            rolling.push_back({wheel.id(), rest, rest, rest});
        }
        held.wheels = std::move(rolling);

        const auto& vehicle = *entity.get<components::Vehicle>();
        VehicleDesc wanted{.torque = vehicle.torque,
                           .top_rpm = vehicle.top_rpm,
                           .brakes = vehicle.brakes,
                           .hand_brake = vehicle.hand_brake_torque,
                           .sway_bar = vehicle.sway_bar,
                           .most_lean = radians(vehicle.most_lean)};
        for (std::size_t i = 0; i < wheels.size(); ++i) {
            const auto& wheel = *wheels[i].get<components::Wheel>();
            wanted.wheels.push_back({.place = held.wheels[i].rest.position,
                                     .radius = wheel.radius,
                                     .width = wheel.width,
                                     .travel = wheel.travel,
                                     .stiffness = wheel.stiffness,
                                     .damping = wheel.damping,
                                     .steers = radians(wheel.steers),
                                     .grip = wheel.grip,
                                     .drives = wheel.drives,
                                     .has_hand_brake = wheel.has_hand_brake});
        }
        if (held.vehicle != NO_VEHICLE && held.body == body && held.made_from == wanted)
            return;
        m_bodies.remove_vehicle(held.vehicle);
        held.vehicle = wanted.wheels.empty() ? NO_VEHICLE : m_bodies.create_vehicle(wanted, body);
        held.made_from = std::move(wanted);
        held.body = body;
    }

    void VehicleKeeper::sync(ecs::World& world, const FindBody& find_body) {
        for (auto& held : m_held | std::views::values)
            held.is_present = false;
        std::vector<ecs::Entity> vehicles;
        world.each<const components::Vehicle>([&](const ecs::Entity& entity, const auto&) {
            if (entity.has<components::Transform>())
                vehicles.push_back(entity);
        });
        for (const auto& entity : vehicles)
            if (const auto body = find_body(entity); body != INVALID_BODY)
                hold(entity, body);
        std::erase_if(m_held, [this](const auto& entry) {
            if (!entry.second.is_present)
                m_bodies.remove_vehicle(entry.second.vehicle);
            return !entry.second.is_present;
        });
    }

    void VehicleKeeper::drive(const ecs::World& world) {
        for (const auto& [id, held] : m_held) {
            if (held.vehicle == NO_VEHICLE)
                continue;
            const auto& vehicle = *world.entity(id).get<components::Vehicle>();
            VehicleInput input{.throttle = std::clamp(vehicle.throttle, -1.0f, 1.0f),
                               .steer = std::clamp(vehicle.steer, -1.0f, 1.0f),
                               .brake = std::clamp(vehicle.brake, 0.0f, 1.0f),
                               .hand_brake = std::clamp(vehicle.hand_brake, 0.0f, 1.0f)};
            if (input.throttle * vehicle.speed < 0.0f && std::abs(vehicle.speed) > TURNING_BACK)
                input.brake = std::max(input.brake, std::abs(std::exchange(input.throttle, 0.0f)));
            m_bodies.drive_vehicle(held.vehicle, input);
        }
    }

    void VehicleKeeper::read(const ecs::World& world) {
        for (auto& [id, held] : m_held) {
            if (held.vehicle == NO_VEHICLE || !world.is_alive(id))
                continue;
            const auto reading = m_bodies.read_vehicle(held.vehicle);
            auto* vehicle = world.entity(id).get_mut<components::Vehicle>();
            vehicle->speed = reading.speed;
            vehicle->rpm = reading.rpm;
            vehicle->gear = reading.gear;
            for (std::size_t i = 0; i < std::min(held.wheels.size(), reading.wheels.size()); ++i) {
                const auto& [position, rotation, slip, is_on_ground] = reading.wheels[i];
                auto& rolling = held.wheels[i];
                rolling.previous = rolling.current;
                rolling.current = {position, rotation * rolling.rest.rotation};
                if (!world.is_alive(rolling.entity))
                    continue;
                auto* wheel = world.entity(rolling.entity).get_mut<components::Wheel>();
                wheel->slip = slip;
                wheel->is_on_ground = is_on_ground;
            }
        }
    }

    void VehicleKeeper::show(const ecs::World& world, const f32 alpha) const {
        for (const auto& [id, held] : m_held) {
            if (held.vehicle == NO_VEHICLE || !world.is_alive(id))
                continue;
            const auto body = world.entity(id);
            const auto origin = ecs::world_position(body);
            const auto turn = ecs::world_rotation(body);
            for (const auto& rolling : held.wheels) {
                if (!world.is_alive(rolling.entity))
                    continue;
                const auto wheel = world.entity(rolling.entity);
                const auto parent = wheel.parent();
                const auto position = rolling.previous.position.lerp(rolling.current.position, alpha);
                const auto rotation = rolling.previous.rotation.slerp(rolling.current.rotation, alpha);
                auto* transform = wheel.get_mut<components::Transform>();
                transform->position = ecs::world_to_local(parent, origin + turn * position);
                transform->rotation = ecs::world_rotation(parent).inverse() * turn * rotation;
            }
        }
    }

    void VehicleKeeper::reset() {
        for (const auto& held : m_held | std::views::values)
            m_bodies.remove_vehicle(held.vehicle);
        m_held.clear();
    }
} // namespace star::physics
