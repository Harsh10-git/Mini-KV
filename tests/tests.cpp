#include "store.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

static int failures = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        if (!(cond)) {                                                              \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
            ++failures;                                                             \
        }                                                                           \
    } while (0)

void test_set_get_del() {
    Store s;
    CHECK(!s.get("missing").has_value());
    s.set("name", "Harsh");
    CHECK(s.get("name").value() == "Harsh");
    s.set("name", "Kumar");
    CHECK(s.get("name").value() == "Kumar");
    CHECK(s.del("name"));
    CHECK(!s.del("name"));
    CHECK(!s.get("name").has_value());
}

void test_keys_sorted() {
    Store s;
    s.set("b", "1");
    s.set("a", "2");
    s.set("c", "3");
    const auto k = s.keys();
    CHECK(k.size() == 3);
    CHECK(k[0] == "a" && k[1] == "b" && k[2] == "c");
}

void test_ttl_values() {
    Store s;
    CHECK(s.ttl("nope") == -2);
    s.set("k", "v");
    CHECK(s.ttl("k") == -1);
    CHECK(s.expire("k", 100));
    const long left = s.ttl("k");
    CHECK(left > 0 && left <= 100);
    CHECK(!s.expire("nope", 10));
}

void test_expire_immediately() {
    Store s;
    s.set("k", "v");
    CHECK(s.expire("k", 0));
    CHECK(!s.get("k").has_value());
    CHECK(s.size() == 0);
}

void test_expire_after_waiting() {
    Store s;
    s.set("k", "v");
    s.expire("k", 1);
    CHECK(s.get("k").has_value());
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));
    CHECK(!s.get("k").has_value());
}

void test_set_clears_expiry() {
    Store s;
    s.set("k", "v");
    s.expire("k", 100);
    s.set("k", "new");
    CHECK(s.ttl("k") == -1);
}

void test_save_and_load_roundtrip() {
    const std::string path = "test_roundtrip.db";
    {
        Store s;
        s.set("plain", "hello world");
        s.set("weird", "tab\there\nnewline and back\\slash");
        s.set("timed", "soon");
        s.expire("timed", 100);
        s.set("gone", "x");
        s.expire("gone", 0);
        CHECK(s.save(path));
    }
    {
        Store s;
        CHECK(s.load(path));
        CHECK(s.get("plain").value() == "hello world");
        CHECK(s.get("weird").value() == "tab\there\nnewline and back\\slash");
        CHECK(s.ttl("timed") > 0);
        CHECK(!s.get("gone").has_value());
        CHECK(s.size() == 3);
    }
    std::remove(path.c_str());
}

void test_control_characters_roundtrip() {
    const std::string path = "test_controls.db";
    const std::string weird = std::string("a\tb\nc\rd\\e") + "\\t" + " tail\\";
    {
        Store s;
        s.set("key\\with\\slash", weird);
        CHECK(s.save(path));
    }
    {
        Store s;
        CHECK(s.load(path));
        const auto value = s.get("key\\with\\slash");
        CHECK(value.has_value());
        CHECK(value.value() == weird);
    }
    std::remove(path.c_str());
}

void test_empty_value_roundtrip() {
    const std::string path = "test_empty.db";
    {
        Store s;
        s.set("k", "");
        CHECK(s.save(path));
    }
    {
        Store s;
        CHECK(s.load(path));
        const auto value = s.get("k");
        CHECK(value.has_value());
        CHECK(value.value().empty());
    }
    std::remove(path.c_str());
}

void test_save_leaves_no_temp_file() {
    const std::string path = "test_tmp.db";
    {
        Store s;
        s.set("k", "v");
        CHECK(s.save(path));
    }
    CHECK(!std::filesystem::exists(path + ".tmp"));
    std::remove(path.c_str());
}

void test_load_missing_file() {
    Store s;
    CHECK(!s.load("this_file_does_not_exist.db"));
}

void test_failed_load_keeps_existing_data() {
    Store s;
    s.set("keep", "me");
    CHECK(!s.load("this_file_also_does_not_exist.db"));
    const auto value = s.get("keep");
    CHECK(value.has_value());
    CHECK(value.value() == "me");
}

void test_load_rejects_corruption() {
    const std::string path = "test_corrupt.db";
    {
        std::ofstream out(path, std::ios::binary);
        out << "this-line-has-no-tabs\n";
    }
    Store s;
    CHECK(!s.load(path));
    CHECK(s.size() == 0);
    std::remove(path.c_str());
}

void test_load_accepts_crlf() {
    const std::string path = "test_crlf.db";
    {
        std::ofstream out(path, std::ios::binary);
        out << "k\tv\t-1\r\n";
    }
    Store s;
    CHECK(s.load(path));
    const auto value = s.get("k");
    CHECK(value.has_value());
    CHECK(value.value() == "v");
    std::remove(path.c_str());
}

int main() {
    test_set_get_del();
    test_keys_sorted();
    test_ttl_values();
    test_expire_immediately();
    test_expire_after_waiting();
    test_set_clears_expiry();
    test_save_and_load_roundtrip();
    test_control_characters_roundtrip();
    test_empty_value_roundtrip();
    test_save_leaves_no_temp_file();
    test_load_missing_file();
    test_failed_load_keeps_existing_data();
    test_load_rejects_corruption();
    test_load_accepts_crlf();

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cerr << failures << " check(s) failed.\n";
    return 1;
}
