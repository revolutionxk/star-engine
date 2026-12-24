#include "star/publish/phone_launcher.hpp"

#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/platform/system.hpp"
#include "star/publish/android_tools.hpp"

namespace star::publish {
    constexpr const char* WAIT_FOR_ANDROID = "while [ \"$(getprop sys.boot_completed)\" != 1 ]; do sleep 1; done";

    static platform::ProcessResult run(const std::vector<std::string>& program, std::vector<std::string> arguments) {
        arguments.insert(arguments.begin(), program.begin(), program.end());
        return platform::run_and_read(arguments);
    }

    static std::vector<std::string> lines_of(const std::string& text) {
        std::vector<std::string> lines;
        for (const auto part : text | std::views::split('\n')) {
            std::string line{part.begin(), part.end()};
            line.erase(line.find_last_not_of("\r ") + 1);
            if (!line.empty())
                lines.push_back(std::move(line));
        }
        return lines;
    }

    static std::optional<std::string> find_iphone(const std::vector<std::string>& simctl) {
        const auto listed =
            nlohmann::json::parse(run(simctl, {"list", "devices", "available", "--json"}).output, nullptr, false);
        std::optional<std::string> found;
        for (const auto& devices : listed.value("devices", nlohmann::json::object()))
            for (const auto& device : devices) {
                if (!device.value("name", "").starts_with("iPhone"))
                    continue;
                if (device.value("state", "") == "Booted")
                    return device.value("udid", "");
                if (!found)
                    found = device.value("udid", "");
            }
        return found;
    }

    static bool show_iphone(const std::string& phone) {
        return platform::run_process({"/usr/bin/open", "devices://device/open?id=" + phone}) ||
               platform::run_process({"/usr/bin/open", "-a", "Simulator"});
    }

    static bool open_on_iphone(const ExportedGame& game) {
        const std::vector<std::string> simctl{"/usr/bin/xcrun", "simctl"};
        const auto phone = find_iphone(simctl);
        return phone && run(simctl, {"bootstatus", *phone, "-b"}).exit_code == 0 && show_iphone(*phone) &&
               run(simctl, {"install", *phone, game.location.string()}).exit_code == 0 &&
               run(simctl, {"launch", "--terminate-running-process", *phone, game.id}).exit_code == 0;
    }

    static std::optional<std::string> find_android(const std::string& adb) {
        constexpr std::string_view READY = "\tdevice";
        for (const auto& line : lines_of(run({adb}, {"devices"}).output))
            if (line.ends_with(READY))
                return line.substr(0, line.size() - READY.size());
        return std::nullopt;
    }

    static bool start_emulator(const AndroidTools& tools) {
        const auto emulator = tools.program("emulator", "emulator");
        for (const auto& name : lines_of(run({emulator}, {"-list-avds"}).output))
            if (!name.contains(' '))
                return platform::start_process({emulator, "-avd", name});
        return false;
    }

    static bool open_on_android(const ExportedGame& game) {
        const auto tools = AndroidTools::find();
        if (!tools)
            return false;
        const auto adb = tools->program("platform-tools", "adb");
        auto phone = find_android(adb);
        if (!phone && start_emulator(*tools) && run({adb}, {"wait-for-device"}).exit_code == 0)
            phone = find_android(adb);
        if (!phone)
            return false;
        const std::vector<std::string> device{adb, "-s", *phone};
        return run(device, {"shell", WAIT_FOR_ANDROID}).exit_code == 0 &&
               run(device, {"install", "-r", game.location.string()}).exit_code == 0 &&
               run(device, {"shell", "am", "start", "-S", "-n", game.id + "/" + std::string{ANDROID_ACTIVITY}})
                       .exit_code == 0;
    }

    bool is_for_phones(const System system) {
        return system == System::Android || system == System::IPhoneSimulator;
    }

    bool open_on_phone(const System system, const ExportedGame& game) {
        return system == System::Android ? open_on_android(game) : open_on_iphone(game);
    }
} // namespace star::publish
