# MiniKV

A small Redis-style key-value store for the command line, written in C++17.
Type commands, store values, make them expire, and your data survives restarts.

## Features

- Commands: `SET`, `GET`, `DEL`, `EXPIRE`, `TTL`, `KEYS`, `SAVE`, `HELP`, `EXIT`
- Per-key expiry (TTL) using lazy expiration, with no background thread
- Persistence to a plain text file; keys that expired while the program was closed are dropped on load
- Durable, atomic saving: data is written to a temp file, flushed to disk, then atomically renamed over the real one
- Corrupt databases are rejected at startup instead of being silently overwritten
- Automated tests (`ctest`) and a CMake build

## Build and run

Requires a C++17 compiler and CMake 3.14+.

```bash
git clone https://github.com/Harsh10-git/Mini-KV.git
cd Mini-KV
cmake -S . -B build
cmake --build build
./build/minikv            # stores data in ./data.db
./build/minikv my.db      # or choose a file
```

Run the tests:

```bash
cd build && ctest --output-on-failure
```

No CMake? This also works:

```bash
g++ -std=c++17 -Wall -Wextra -Isrc src/main.cpp src/store.cpp -o minikv
```

## Example session

```
> SET name Harsh Kumar
OK
> GET name
Harsh Kumar
> EXPIRE name 30
1
> TTL name
30
> KEYS
name
> DEL name
1
```

## Project structure

```
src/store.hpp, src/store.cpp   the storage engine (no input/output)
src/main.cpp                   the command-line interface
tests/tests.cpp                automated tests for the engine
CMakeLists.txt                 build configuration
```

The engine is separate from the command-line code, so it can be tested on its own
and reused by other programs.

## Design notes

- **Storage:** `std::unordered_map<std::string, Entry>`, where an `Entry` holds the value
  and an optional expiry time. Average O(1) for get, set and delete.
- **Expiry:** lazy. A key is checked and removed when it is accessed, and all keys are
  purged when listing, counting or saving.
- **Persistence:** one line per key (`key<TAB>value<TAB>expiry`). Tabs, newlines, carriage
  returns and backslashes inside keys and values are escaped. Expiry times are stored as
  absolute wall-clock seconds, so deadlines still make sense after a restart.
- **Durability:** the temp file is flushed with `fsync` (POSIX) before the atomic rename, and
  the parent directory is synced afterwards where supported, so an interrupted save cannot
  leave a half-written database. On Windows the replace is done with `MoveFileEx`.
- **Loading is all-or-nothing:** a malformed line makes `load()` fail without touching the
  current in-memory data, and the CLI refuses to start rather than overwrite a file it could
  not read.
- **Clock:** TTL uses `system_clock`, so changing the system time also changes expiry
  deadlines. This is what allows deadlines to survive a restart.
- **Trade-off:** every change rewrites the whole file. This is simple and safe, but O(n) per write.

## Ideas for improvement

- Append-only log with periodic compaction instead of rewriting the whole file
- Thread safety (`std::mutex`) and a TCP server so several clients can connect
- More commands: `INCR`, `EXISTS`, `RENAME`
- Switch the tests to GoogleTest or Catch2