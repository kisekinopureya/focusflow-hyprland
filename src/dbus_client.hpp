#pragma once

#include <memory>
#include <string_view>

class DbusClient {
public:
    virtual ~DbusClient() = default;

    virtual void update_active_window(std::string_view class_name,
                                      std::string_view title,
                                      std::string_view id) = 0;
};

std::unique_ptr<DbusClient> make_dbus_client();
