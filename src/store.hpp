#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <unordered_map>

class Store {
public:
    using Clock = std::chrono::system_clock;

    void set(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key);
    bool del(const std::string& key);
    bool expire(const std::string& key, long seconds);

private:
    struct Entry {
        std::string value;
        std::optional<Clock::time_point> expires_at;
    };

    bool is_expired(const Entry& entry) const;
    void purge_if_expired(const std::string& key);

    std::unordered_map<std::string, Entry> data_;
};
