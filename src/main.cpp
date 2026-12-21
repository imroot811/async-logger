#include "AsyncLogger.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Simple synchronous logger for speed comparison
class SyncLogger {
public:
    explicit SyncLogger(const std::string& filename) : file_(filename, std::ios::trunc) {}

    void log(const std::string& message) {
        std::lock_guard<std::mutex> lock(mtx_);
        file_ << message << '\n';
        file_.flush(); // Forces immediate disk write every single time
    }

private:
    std::ofstream file_;
    std::mutex mtx_;
};

// Helper to verify zero messages were lost during shutdown
size_t countLines(const std::string& filename) {
    std::ifstream file(filename);
    size_t lines = 0;
    std::string line;
    while (std::getline(file, line)) {
        ++lines;
    }
    return lines;
}

void runSampleDemo() {
    std::cout << "1. Writing realistic multi-threaded logs to demo_app.log...\n";
    AsyncLogger logger("demo_app.log");

    auto simulateWorker = [&logger](int workerId) {
        logger.log(LogLevel::INFO,  "Worker " + std::to_string(workerId) + " connected to database");
        logger.log(LogLevel::WARN,  "Worker " + std::to_string(workerId) + " cache miss on user_session");
        logger.log(LogLevel::INFO,  "Worker " + std::to_string(workerId) + " processed payment of 1499 INR");
        logger.log(LogLevel::ERROR, "Worker " + std::to_string(workerId) + " retry triggered after 120ms latency");
    };

    std::vector<std::thread> workers;
    for (int i = 1; i <= 4; ++i) {
        workers.emplace_back(simulateWorker, i);
    }
    for (auto& t : workers) {
        t.join();
    }
}

void runBenchmark() {
    const int numThreads = 4;
    const int logsPerThread = 50000;
    const int totalLogs = numThreads * logsPerThread;

    std::cout << "\n2. Running Benchmark (" << numThreads << " threads, "
              << totalLogs << " total messages)...\n";

    // --- Synchronous Logger Test ---
    auto syncStart = std::chrono::high_resolution_clock::now();
    {
        SyncLogger syncLog("sync_bench.log");
        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&syncLog, logsPerThread, t]() {
                for (int i = 0; i < logsPerThread; ++i) {
                    syncLog.log("Thread " + std::to_string(t) + " event #" + std::to_string(i));
                }
            });
        }
        for (auto& th : threads) th.join();
    }
    auto syncEnd = std::chrono::high_resolution_clock::now();
    auto syncMs = std::chrono::duration_cast<std::chrono::milliseconds>(syncEnd - syncStart).count();

    // --- Async Logger Test ---
    auto asyncStart = std::chrono::high_resolution_clock::now();
    {
        AsyncLogger asyncLog("async_bench.log");
        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t) {
            threads.emplace_back([&asyncLog, logsPerThread, t]() {
                for (int i = 0; i < logsPerThread; ++i) {
                    asyncLog.log(LogLevel::INFO, "Thread " + std::to_string(t) + " event #" + std::to_string(i));
                }
            });
        }
        for (auto& th : threads) th.join();
    }
    auto asyncEnd = std::chrono::high_resolution_clock::now();
    auto asyncMs = std::chrono::duration_cast<std::chrono::milliseconds>(asyncEnd - asyncStart).count();

    double speedup = static_cast<double>(syncMs) / (asyncMs > 0 ? asyncMs : 1);

    std::cout << "   [Sync Logger]   Time: " << syncMs  << " ms\n";
    std::cout << "   [Async Logger]  Time: " << asyncMs << " ms\n";
    std::cout << "   [Speedup]       " << speedup << "x faster\n";
    std::cout << "   [Integrity]     " << countLines("async_bench.log")
              << " / " << totalLogs << " logs safely written to disk.\n";
}

int main() {
    runSampleDemo();
    runBenchmark();
    return 0;
}
