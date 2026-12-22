#include "star/ecs/entity_path.hpp"

#include <algorithm>
#include <vector>

namespace star::ecs {
    static std::vector<Entity> line_of(const Entity& entity) {
        std::vector<Entity> line;
        for (auto step = entity; step.is_valid() && step.parent().is_valid(); step = step.parent())
            line.push_back(step);
        std::ranges::reverse(line);
        return line;
    }

    static Entity child_named(const Entity& parent, const std::string_view name) {
        for (const auto& child : parent.children())
            if (child.name() == name)
                return child;
        return {};
    }

    static Entity find_below(const Entity& parent, const std::string_view name) {
        if (const auto child = child_named(parent, name); child.is_valid())
            return child;
        for (const auto& child : parent.children())
            if (const auto found = find_below(child, name); found.is_valid())
                return found;
        return {};
    }

    std::string path_between(const Entity& from, const Entity& to) {
        const auto start = line_of(from);
        const auto end = line_of(to);
        const auto [left, arrived] = std::ranges::mismatch(start, end);
        const bool is_near = left != start.begin();
        std::string path;
        if (is_near)
            for (auto step = left; step != start.end(); ++step)
                path += path.empty() ? ".." : "/..";
        if (is_near && path.empty())
            path = ".";
        for (auto step = arrived; step != end.end(); ++step)
            path += (path.empty() ? "" : "/") + std::string{step->name()};
        return path;
    }

    Entity find_by_path(const Entity& root, const Entity& from, std::string_view path) {
        if (path.empty() || !root.is_valid())
            return {};
        const bool is_near = path.starts_with('.') && from.is_valid();
        auto place = is_near ? from : root;
        for (bool is_first = true; place.is_valid() && !path.empty(); is_first = false) {
            const auto end = std::min(path.find('/'), path.size());
            const auto step = path.substr(0, end);
            path.remove_prefix(std::min(end + 1, path.size()));
            if (is_near && step == "..")
                place = place.parent();
            else if (!is_near || step != ".")
                place = is_first && !is_near ? find_below(place, step) : child_named(place, step);
        }
        return place;
    }
} // namespace star::ecs
