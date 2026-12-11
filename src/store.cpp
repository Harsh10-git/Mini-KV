#include "store.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace {
    std::string escape(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (char c : s) {
            switch(c) {
                case '\\': out += "\\\\"; break;
                case '\t': out += "\\t"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                default: out += c;
            }
        }
        return out;
    }

    std::string unescape(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for(std::size_t i=0; i<s.size(); ++i) {
            if(s[i] == '\\' && i+1 < s.size()) {
                const char next = s[++i];
                if(next == 't') {
                    out += '\t';
                } 
                else if( next == 'n') {
                    out += '\n';
                }
                else if(next == 'r') {
                    out += '\r';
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

    void remove_quietly(const std::string& path) {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }

#if !defined(_WIN32)
    // Flush the temp file to disk before the rename so a power loss cannot
    // leave a renamed-but-empty database behind.
    bool fsync_file(const std::string& path) {
        const int fd = ::open(path.c_str(), O_RDONLY);
        if(fd < 0) {
            return false;
        }
        const bool ok = ::fsync(fd) == 0;
        ::close(fd);
        return ok;
    }

    // Best effort: persist the rename itself. Not all platforms allow fsync
    // on a directory, so failures here are intentionally ignored.
    void fsync_parent_directory(const std::string& path) {
        std::filesystem::path parent = std::filesystem::path(path).parent_path();
        if(parent.empty()) {
            parent = ".";
        }
        int flags = O_RDONLY;
#ifdef O_DIRECTORY
        flags |= O_DIRECTORY;
#endif
        const int fd = ::open(parent.c_str(), flags);
        if(fd >= 0) {
            ::fsync(fd);
            ::close(fd);
        }
    }
#endif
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
        std::ofstream out(tmp, std::ios::trunc | std::ios::binary);
        if(!out) {
            return false;
        }
        for(const auto & [key,entry] : data_) {
            if (is_expired(entry)) {
                continue;
            }
            long long expirey = -1;
            if(entry.expires_at) {
                // Round up: truncating here could expire a key up to a second
                // earlier after a reload.
                expirey = std::chrono::ceil<std::chrono::seconds>(
                              entry.expires_at->time_since_epoch())
                              .count();
            }
            out << escape(key) << '\t' << escape(entry.value) << '\t' << expirey << '\n';
        }
        out.flush();
        if(!out) {
            remove_quietly(tmp);
            return false;
        }
    }

#if !defined(_WIN32)
    if(!fsync_file(tmp)) {
        remove_quietly(tmp);
        return false;
    }
#endif

#if defined(_WIN32)
    // std::filesystem::rename is not guaranteed to replace an existing file on
    // every Windows implementation, so ask Win32 to replace it explicitly.
    if(!MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        remove_quietly(tmp);
        return false;
    }
#else
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if(ec) {
        remove_quietly(tmp);
        return false;
    }
    fsync_parent_directory(path);
#endif
    return true;
}

bool Store::load(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if(!in) {
        return false;
    }

    // Parse into a temporary map so a corrupt file leaves existing data alone.
    std::unordered_map<std::string, Entry> loaded;
    std::string line;
    bool ok = true;
    while(std::getline(in, line)) {
        if(!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if(line.empty()) {
            continue;
        }

        const auto tab1 = line.find('\t');
        if(tab1 == std::string::npos) {
            ok = false;
            break;
        }

        const auto tab2 = line.find('\t', tab1 + 1);
        if(tab2 == std::string::npos) {
            ok = false;
            break;
        }

        long long expirey = -1;
        const std::string expiry_text = line.substr(tab2 + 1);
        try{
            std::size_t used = 0;
            expirey = std::stoll(expiry_text, &used);
            if(used != expiry_text.size()) {
                ok = false;
                break;
            }
        }
        catch(...) {
            ok = false;
            break;
        }

        Entry entry;
        entry.value = unescape(line.substr(tab1 + 1,tab2 - tab1 - 1));
        if(expirey >= 0) {
            entry.expires_at = Clock::time_point{} + std::chrono::seconds(expirey);
        }
        if(is_expired(entry)) {
            continue;
        }
        loaded[unescape(line.substr(0, tab1))] = std::move(entry);
    }
    if(in.bad()) {
        ok = false;
    }
    if(!ok) {
        return false;
    }

    data_ = std::move(loaded);
    return true;
}
