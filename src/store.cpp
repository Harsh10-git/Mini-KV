#include "store.hpp"
#include<algorithm>


bool Store::is_expired(const Entry& entry) const {
    return entry.expires_at && Clock::now() >= *entry.expires_at;
}

void Store::purge_if_expired(const std::string& key) {
    auto it = data_.find(key);
    if (it != data_.end() && is_expired(it->second)) {
        data_.erase(it);
    }
}

void Store::purge_all_expired() {
    for (auto it = data_.begin(); it != data_.end();) {
        if(is_expired(it->second)) {
            it = data_.erase(it);
        }
        else {
            ++it;
        }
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

long Store::ttl(const std::string& key) {
    purge_if_expired(key);
    auto it = data_.find(key);
    if(it == data_.end()) {
        return -2;
    }
    if(!it -> second.expires_at) {
        return -1;
    }
    
    auto remaining = std::chrono::ceil<std::chrono::seconds>(*it-> second.expires_at - Clock::now());
    return remaining.count() < 0 ? 0 : static_cast<long>(remaining.count());
}

std::vector<std::string> Store::keys() {
    purge_all_expired();
    std::vector<std::string> result;
    result.reserve(data_.size());
    for(const auto& kv: data_) {
        result.push_back(kv.first);
    }
    std::sort(result.begin(),result.end());
    return result;
}

std::size_t Store::size() {
    purge_all_expired();
    return data_.size();
}