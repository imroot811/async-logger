#pragma once

#include <condition_variable>
#include <fstream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>

enum class LogLevel {
    INFO,
    WARN,
    ERROR
};

class AsyncLogger {
public:
    explicit AsyncLogger(const std::string& filename);
    ~AsyncLogger();

    AsyncLogger(const AsyncLogger&) = delete;
    AsyncLogger& operator=(const AsyncLogger&) = delete;

    void log(LogLevel level, const std::string& message);

private:
    void processLogs(); // Runs on the dedicated background thread
    std::string formatMessage(LogLevel level, const std::string& message) const;
    std::string levelToString(LogLevel level) const;

    std::ofstream logFile_;
    std::queue<std::string> logQueue_;
    std::mutex queueMutex_;
    std::condition_variable cv_;
    std::thread backgroundThread_;
    bool stop_ = false;
};
