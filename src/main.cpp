#include "store.hpp"

#include <cctype>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>

namespace {
    std::string to_upper(std::string s) {
        for(char& c : s) {
            c = static_cast <char> (std::toupper(static_cast<unsigned char>(c)));
        }
        return s;
    }

    bool parse_seconds(const std::string& text, long& out) {
        try {
            std::size_t used = 0;
            out = std::stol(text,&used);
            return used == text.size() && out >= 0;
        }catch(...) {
            return false;
        }
    }

    void print_help() {
        std:: cout <<
        "Commands:\n"
        "  SET key value...    store a value (must be non-empty; spaces allowed)\n"
        "  GET key             read a value\n"
        "  DEL key             delete a key\n"
        "  EXPIRE key seconds  make the key expire after this many seconds (0 = now)\n"
        "  TTL key             seconds left( -1 = no expiry, -2 = missing)\n"
        "  KEYS                list all the keys\n"
        "  SAVE                write data to disk now\n"
        "  HELP                show this help\n"
        "  EXIT / QUIT         quit\n";
    }
}

int main(int argc, char** argv) {

    const std::string db_path = argc > 1 ? argv[1] : "data.db";

    std::error_code ec;
    const bool db_exists = std::filesystem::exists(db_path, ec);

    Store store;
    if(store.load(db_path)) {
        std::cout << "Loaded " << store.size() << " key(s) from " << db_path << "\n";
    }
    else if(db_exists || ec) {
        // Never start with an empty store and then overwrite a file we failed
        // to read: that would silently destroy the existing data.
        std::cerr << "ERR could not load '" << db_path
                  << "'; refusing to start so the existing file is not overwritten.\n";
        return 1;
    }
    std::cout << "Mini-KV ready. Type HELP for full commands.\n";

    auto persist = [&]() {
        if(!store.save(db_path)) {
            std::cout << "WARN could not write " << db_path << "\n";
        }
    };

    std::string line;
    while(true) {
        std::cout << "> " << std::flush;
        if(!std::getline(std::cin,line)) {
            break;
        }

        std::istringstream input(line);
        std::string command;

        if (!(input >> command)) {
            continue;
        }
        command = to_upper(command);

        if(command == "SET") {
            std::string key, value;
            input >> key;
            std::getline(input >> std::ws,value);
            if(key.empty() || value.empty()) {
                std::cout << "ERR usage: SET key value (value must not be empty)\n";
                continue;
            }
            store.set(key,value);
            persist();
            std::cout << "OK\n";
        }
        else if (command == "GET") {
            std::string key;
            if(!(input >> key)) {
                std::cout << "ERR usage: GET key\n";
                continue;
            }
            const auto value = store.get(key);
            std::cout << (value ? *value : "(nil)") << "\n";
        }
        else if(command == "DEL") {
            std::string key;
            if(!(input >> key)) {
                std::cout << "ERR usage: DEL key\n";
                continue;
            }
            const bool removed = store.del(key);
            if(removed) {
                persist();
            }
            std::cout << (removed ? "1" : "0") << "\n";
        }
        else if(command == "EXPIRE") {
            std::string key, secs_text;
            long secs = 0;
            if(!(input >> key >> secs_text) || !parse_seconds(secs_text, secs)) {
                std::cout << "ERR usage: EXPIRE key seconds\n";
                continue;
            }
            const bool ok = store.expire(key, secs);
            if(ok) {
                persist();
            }
            std::cout << (ok ? "1" : "0") << "\n";
        }
        else if(command == "TTL") {
            std::string key;
            if(!(input >> key)) {
                std::cout << "ERR usage: TTL key\n";
                continue;
            }
            std::cout << store.ttl(key) << "\n";
        }
        else if(command == "KEYS") {
            const auto all = store.keys();
            if(all.empty()) {
                std::cout << "(empty)\n";
            }
            for(const auto& key: all) {
                std::cout << key << "\n";
            }
        }
        else if(command == "SAVE") {
            persist();
            std::cout << "OK\n";
        }
        else if(command == "HELP") {
            print_help();
        }
        else if(command == "EXIT" || command == "QUIT") {
            break;
        }
        else {
            std::cout << "ERR unknown command '" << command << "'(type HELP)\n";
        }
    }

    persist();
    std::cout << "Bye.\n";
    return 0;
}
