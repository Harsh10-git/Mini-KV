#include "store.hpp"

bool Store::is_expired(const Entry& entry) const {
    return entry.expires_at && Clock::now() >= *entry.expires_at;
}

void Store::purge_if_expired(const std::string& key) {
    auto it = data_.find(key);
    if (it != data_.end() && is_expired(it->second)) {
        data_.erase(it);
    }
}

void Store::set(const std::string& key, const std::string& value) {
    data_[key] = Entry{value, std::nullopt};
}

std::optional<std::string> Store::get(const std::string& key) {
    purge_if_expired(key);
    auto it = data_.find(key);
    if (it == data_.end()) {
        return std::nullopt;
    }
    return it->second.value;
}

bool Store::del(const std::string& key) {
    purge_if_expired(key);
    return data_.erase(key) > 0;
}

bool Store::expire(const std::string& key, long seconds) {
    purge_if_expired(key);
    auto it = data_.find(key);
    if (it == data_.end()) {
        return false;
    }
    it->second.expires_at = Clock::now() + std::chrono::seconds(seconds);
    return true;
}