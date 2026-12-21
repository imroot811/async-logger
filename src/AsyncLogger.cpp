#include "AsyncLogger.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

AsyncLogger::AsyncLogger(const std::string& filename) {
    logFile_.open(filename, std::ios::out | std::ios::trunc);
    if (!logFile_.is_open()) {
        throw std::runtime_error("Failed to open log file: " + filename);
    }
    backgroundThread_ = std::thread(&AsyncLogger::processLogs, this);
}

AsyncLogger::~AsyncLogger() {
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        stop_ = true;
    }
    cv_.notify_one();

    if (backgroundThread_.joinable()) {
        backgroundThread_.join();
    }

    if (logFile_.is_open()) {
        logFile_.close();
    }
}

void AsyncLogger::log(LogLevel level, const std::string& message) {
    std::string formatted = formatMessage(level, message);

    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        logQueue_.push(std::move(formatted));
    }

    cv_.notify_one();
}

void AsyncLogger::processLogs() {
    while (true) {
        std::queue<std::string> localBatch;

        {
            std::unique_lock<std::mutex> lock(queueMutex_);

            cv_.wait(lock, [this]() {
                return !logQueue_.empty() || stop_;
            });

            if (stop_ && logQueue_.empty()) {
                break;
            }

            localBatch.swap(logQueue_);
        }

        while (!localBatch.empty()) {
            logFile_ << localBatch.front() << '\n';
            localBatch.pop();
        }
        logFile_.flush();
    }
}

std::string AsyncLogger::formatMessage(LogLevel level, const std::string& message) const {
    auto now = std::chrono::system_clock::now();
    auto timeT = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  now.time_since_epoch()) % 1000;

    std::tm localTm{};
#ifdef _WIN32
    localtime_s(&localTm, &timeT);
#else
    localtime_r(&timeT, &localTm);
#endif

    std::ostringstream oss;
    oss << std::put_time(&localTm, "%Y-%m-%d %H:%M:%S")
        << '.' << std::setfill('0') << std::setw(3) << ms.count()
        << " [" << levelToString(level) << "] "
        << "[Thread-" << std::this_thread::get_id() << "] "
        << message;

    return oss.str();
}

std::string AsyncLogger::levelToString(LogLevel level) const {
    switch (level) {
        case LogLevel::INFO:  return "INFO ";
        case LogLevel::WARN:  return "WARN ";
        case LogLevel::ERROR: return "ERROR";
        default:              return "INFO ";
    }
}
