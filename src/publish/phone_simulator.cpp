#include "star/publish/phone_simulator.hpp"

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/platform/system.hpp"

namespace star::publish {
    static platform::ProcessResult simctl(std::vector<std::string> arguments) {
        arguments.insert(arguments.begin(), {"/usr/bin/xcrun", "simctl"});
        return platform::run_and_read(arguments);
    }

    static std::optional<std::string> find_phone() {
        const auto listed =
            nlohmann::json::parse(simctl({"list", "devices", "available", "--json"}).output, nullptr, false);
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

    static bool show(const std::string& phone) {
        return platform::run_process({"/usr/bin/open", "devices://device/open?id=" + phone}) ||
               platform::run_process({"/usr/bin/open", "-a", "Simulator"});
    }

    bool open_in_simulator(const ExportedGame& game) {
        const auto phone = find_phone();
        return phone && simctl({"bootstatus", *phone, "-b"}).exit_code == 0 && show(*phone) &&
               simctl({"install", *phone, game.location.string()}).exit_code == 0 &&
               simctl({"launch", "--terminate-running-process", *phone, game.id}).exit_code == 0;
    }
} // namespace star::publish
