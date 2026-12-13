#include "dbus_client.hpp"

#include <systemd/sd-bus.h>

#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

constexpr const char* kServiceName = "com.kisekinopureya.FocusFlow";
constexpr const char* kObjectPath  = "/com/kisekinopureya/FocusFlow";
constexpr const char* kInterface   = "com.kisekinopureya.FocusFlow";
constexpr const char* kMethod      = "UpdateActiveWindow";

class SdBusClient final : public DbusClient {
public:
    SdBusClient() {
        int rc = sd_bus_open_user(&bus_);
        if (rc < 0) {
            throw std::runtime_error(
                std::string("Failed to open user D-Bus via sd-bus: ") + std::strerror(-rc));
        }
    }

    ~SdBusClient() override {
        if (bus_) {
            sd_bus_unref(bus_);
        }
    }

    SdBusClient(const SdBusClient&) = delete;
    SdBusClient& operator=(const SdBusClient&) = delete;

    void update_active_window(std::string_view class_name,
                              std::string_view title,
                              std::string_view id) override {
        sd_bus_error error = SD_BUS_ERROR_NULL;
        sd_bus_message* reply = nullptr;

        std::string c_str(class_name);
        std::string t_str(title);
        std::string i_str(id);

        int rc = sd_bus_call_method(
            bus_,
            kServiceName,
            kObjectPath,
            kInterface,
            kMethod,
            &error,
            &reply,
            "sss",
            c_str.c_str(),
            t_str.c_str(),
            i_str.c_str()
        );

        if (rc < 0) {
            std::cerr << "sd-bus UpdateActiveWindow failed: "
                      << (error.message ? error.message : std::strerror(-rc)) << "\n";
            sd_bus_error_free(&error);
        }

        if (reply) {
            sd_bus_message_unref(reply);
        }
    }

private:
    sd_bus* bus_ = nullptr;
};

}  // namespace

std::unique_ptr<DbusClient> make_dbus_client() {
    return std::make_unique<SdBusClient>();
}
