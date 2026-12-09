#include "store.hpp"

#include<cctype>
#include<iostream>
#include<sstream>
#include<string>

namespace {
    std::string to_upper(std::string s) {
        for(char& c : s) {
            c = static_cast <char> (std::toupper(static_cast<unsigned char>(c)));
        }
        return s;
    }

    void print_help() {
        std:: cout <<
        "Commands:\n"
        "  SET key value...    store a value(spaces allowed in value)\n"
        "  GET key             read a value\n"
        "  DEL key             delete a key\n"
        "  HELP                show this help\n"
        "  EXIT                quit\n";
    }
}

int main() {
    Store store;
    std::cout << "Mini-KV ready. Type HELP for full commands.\n";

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
                std::cout << "ERR usage: SET key value\n";
                continue;
            }
            store.set(key,value);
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
            std::cout << (store.del(key) ? "1" : "0") << "\n";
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
    std::cout << "Bye.\n";
    return 0;
}