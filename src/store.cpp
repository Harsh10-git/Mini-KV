#include "store.hpp"
#include<algorithm>
#include<filesystem>
#include<fstream>

namespace {
    std::string escape(const std::string& s) {
        std::string out;
        for (char c : s) {
            switch(c) {
                case '\\': out += "\\\\"; break;
                case '\t': out += "\\t"; break;
                case '\n': out += "\\n"; break;
                default: out += c;
            }
        }
        return out;
    }

    std::string unescape(const std::string& s) {
        std::string out;
        for(std::size_t i=0; i<s.size(); ++i) {
            if(s[i] == '\\' && i+1 < s.size()) {
                const char next = s[++i];
                if(next == 't') {
                    out += '\t';
                } 
                else if( next == 'n') {
                    out += '\n';
                }
                else {
                    out += next;
                }
            } else {
                out += s[i];
            }
        }
        return out;
    }
}  // namespace section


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

bool Store::save(const std::string& path) const {
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if(!out) {
            return false;
        }
        for(const auto & [key,entry] : data_) {
            if (is_expired(entry)) {
                continue;
            }
            long long expirey = -1;
            if(entry.expires_at) {
                expirey = std::chrono::duration_cast<std::chrono::seconds>(entry.expires_at->time_since_epoch()).count();
            }
            out << escape(key) << '\t' << escape(entry.value) << '\t' << expirey << '\n';
        }
        if(!out) {
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmp,path,ec);
    return !ec;
}

bool Store::load(const std::string& path) {
    std::ifstream in(path);
    if(!in) {
        return false;
    }

    data_.clear();
    std::string line;
    while(std::getline(in, line)) {
        const auto tab1 = line.find('\t');
        if(tab1 == std::string::npos) {
            continue;
        }

        const auto tab2 = line.find('\t', tab1 + 1);
        if(tab2 == std::string::npos) {
            continue;
        }

        long long expirey = -1;
        try{
            expirey = std::stoll(line.substr(tab2 + 1));
        }
        catch(...) {
            continue;
        }

        Entry entry;
        entry.value = unescape(line.substr(tab1 + 1,tab2 - tab1 - 1));
        if(expirey >= 0) {
            entry.expires_at = Clock::time_point{} + std::chrono::seconds(expirey);
        }
        if(is_expired(entry)) {
            continue;
        }
        data_[unescape(line.substr(0, tab1))] = std::move(entry);
    }
    return true;
}