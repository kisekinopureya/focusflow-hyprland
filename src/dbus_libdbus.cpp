#include "dbus_client.hpp"

#include <dbus/dbus.h>

#include <iostream>
#include <stdexcept>
#include <string>

namespace {

constexpr const char* kServiceName = "com.kisekinopureya.FocusFlow";
constexpr const char* kObjectPath  = "/com/kisekinopureya/FocusFlow";
constexpr const char* kInterface   = "com.kisekinopureya.FocusFlow";
constexpr const char* kMethod      = "UpdateActiveWindow";

class LibDbusClient final : public DbusClient {
public:
    LibDbusClient() {
        DBusError err{};
        dbus_error_init(&err);

        conn_ = dbus_bus_get_private(DBUS_BUS_SESSION, &err);
        if (dbus_error_is_set(&err)) {
            std::string msg = err.message ? err.message : "unknown libdbus error";
            dbus_error_free(&err);
            throw std::runtime_error("Failed to open session D-Bus via libdbus-1: " + msg);
        }
        if (!conn_) {
            throw std::runtime_error("Failed to open session D-Bus via libdbus-1");
        }

        dbus_connection_set_exit_on_disconnect(conn_, FALSE);
    }

    ~LibDbusClient() override {
        if (conn_) {
            dbus_connection_close(conn_);
            dbus_connection_unref(conn_);
        }
    }

    LibDbusClient(const LibDbusClient&) = delete;
    LibDbusClient& operator=(const LibDbusClient&) = delete;

    void update_active_window(std::string_view class_name,
                              std::string_view title,
                              std::string_view id) override {
        DBusMessage* msg = dbus_message_new_method_call(
            kServiceName,
            kObjectPath,
            kInterface,
            kMethod
        );
        if (!msg) {
            std::cerr << "libdbus-1: failed to allocate method call\n";
            return;
        }

        std::string c_str(class_name);
        std::string t_str(title);
        std::string i_str(id);

        const char* c_ptr = c_str.c_str();
        const char* t_ptr = t_str.c_str();
        const char* i_ptr = i_str.c_str();

        if (!dbus_message_append_args(
                msg,
                DBUS_TYPE_STRING, &c_ptr,
                DBUS_TYPE_STRING, &t_ptr,
                DBUS_TYPE_STRING, &i_ptr,
                DBUS_TYPE_INVALID)) {
            std::cerr << "libdbus-1: failed to append method arguments\n";
            dbus_message_unref(msg);
            return;
        }

        DBusError err{};
        dbus_error_init(&err);

        DBusMessage* reply = dbus_connection_send_with_reply_and_block(
            conn_, msg, 1000, &err);

        if (dbus_error_is_set(&err)) {
            std::cerr << "libdbus-1 UpdateActiveWindow failed: "
                      << (err.message ? err.message : "error") << "\n";
            dbus_error_free(&err);
        }

        if (reply) {
            dbus_message_unref(reply);
        }
        dbus_message_unref(msg);
    }

private:
    DBusConnection* conn_ = nullptr;
};

}  // namespace

std::unique_ptr<DbusClient> make_dbus_client() {
    return std::make_unique<LibDbusClient>();
}
