#pragma once

#include <functional>
#include <string>

#include "star/math/math.hpp"

namespace star::editor {
    struct Slot {
        enum class Kind : u8 {
            Asset,
            Mesh,
            Entity
        };

        std::function<void(const std::string& name)> accept{};
        std::function<bool(const std::string& name)> fits{};
        std::function<void()> clear{};
        std::function<void()> show{};
        Kind kind{Kind::Asset};

        [[nodiscard]] bool takes(const std::string& name) const {
            return accept && !name.empty() && (!fits || fits(name));
        }
    };

    class SlotHelper {
      public:
        virtual ~SlotHelper() = default;

        virtual void open(const void* asker, const Vector2& at, const Slot& slot, const std::string& current) = 0;
        virtual void open_menu(const void* asker, const Vector2& at, const Slot& slot, const std::string& current) = 0;
        virtual void aim(const void* asker, const Slot& slot) = 0;
        virtual void leave(const void* asker) = 0;
        [[nodiscard]] virtual bool is_aiming_for(const void* asker) const = 0;
    };
} // namespace star::editor
