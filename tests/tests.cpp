#include "store.hpp"

#include<chrono>
#include<cstdio>
#include<thread>
#include <iostream>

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

void test_load_missing_file() {
    Store s;
    CHECK(!s.load("this_file_does_not_exist.db"));
}

int main() {
    test_set_get_del();
    test_keys_sorted();
    test_ttl_values();
    test_expire_immediately();
    test_expire_after_waiting();
    test_set_clears_expiry();
    test_save_and_load_roundtrip();
    test_load_missing_file();

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cerr << failures << " check(s) failed.\n";
    return 1;
}

