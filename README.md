# Async Logger

A lightweight, thread-safe asynchronous file logger written in C++17. Caller threads push formatted log entries into a mutex-protected queue, while a dedicated background thread swaps batches out and writes them to disk to reduce lock contention and I/O blocking.

## Features

- **Asynchronous batch writes**: The worker thread swaps the entire pending queue into a local queue under the lock, then writes and flushes outside the critical section.
- **Thread-safe**: Multiple producer threads can call `log()` concurrently.
- **Log levels**: Supports `INFO`, `WARN`, and `ERROR`.
- **Timestamps & thread IDs**: Each line is formatted with millisecond precision (`YYYY-MM-DD HH:MM:SS.mmm [LEVEL] [Thread-<id>] <message>`) using `localtime_r` (`localtime_s` on Windows).
- **Graceful shutdown**: The destructor signals the worker thread, joins it until all queued messages are flushed, and closes the file.
- **Non-copyable**: Copy constructor and copy assignment operator are deleted.

## Project Structure

```text
async-logger/
├── include/
│   └── AsyncLogger.hpp
└── src/
    ├── AsyncLogger.cpp
    └── main.cpp
```

## Build & Run

Requires a C++17 compiler with pthread support (e.g., `g++`).

```bash
g++ -std=c++17 -O2 -pthread -Iinclude src/AsyncLogger.cpp src/main.cpp -o logger_demo
./logger_demo
```

Running `logger_demo` executes:
1. A multi-threaded demo writing 16 sample messages (4 workers × 4 messages) to `demo_app.log`.
2. A benchmark comparing a synchronous flushing logger (`sync_bench.log`) against `AsyncLogger` (`async_bench.log`) across 4 threads × 50,000 messages (200,000 total).

## Usage

```cpp
#include "AsyncLogger.hpp"

int main() {
    AsyncLogger logger("app.log");
    logger.log(LogLevel::INFO,  "Server started");
    logger.log(LogLevel::WARN,  "Cache miss on user_session");
    logger.log(LogLevel::ERROR, "Retry triggered after 120ms latency");
    return 0; // Destructor flushes remaining logs before closing the file
}
```

Note: The constructor opens the log file with `std::ios::out | std::ios::trunc` and throws `std::runtime_error` if the file cannot be opened.

## Sample Output

`demo_app.log`:

```text
2026-11-18 16:28:50.164 [INFO ] [Thread-140120151807680] Worker 2 connected to database
2026-11-18 16:28:50.164 [WARN ] [Thread-140120151807680] Worker 2 cache miss on user_session
2026-11-18 16:28:50.164 [INFO ] [Thread-140120151807680] Worker 2 processed payment of 1499 INR
2026-11-18 16:28:50.164 [ERROR] [Thread-140120151807680] Worker 2 retry triggered after 120ms latency
```

Benchmark output:

```text
1. Writing realistic multi-threaded logs to demo_app.log...

2. Running Benchmark (4 threads, 200000 total messages)...
   [Sync Logger]   Time: 396 ms
   [Async Logger]  Time: 244 ms
   [Speedup]       1.62295x faster
   [Integrity]     200000 / 200000 logs safely written to disk.
```
