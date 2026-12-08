#pragma once

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

class Logger {
public:
    explicit Logger(const std::string& file_path = "") {
        if (!file_path.empty()) {
            file_.open(file_path, std::ios::out | std::ios::trunc);
            has_file_ = file_.is_open();
        }
    }

    bool is_ready() const {
        return !has_file_ || file_.is_open();
    }

    void log(const std::string& message) {
        std::lock_guard<std::mutex> lock(mutex_);
        std::cout << message << '\n';
        if (file_.is_open())
            file_ << message << '\n';
    }

    static std::string format_time(const std::chrono::system_clock::time_point& point) {
        const std::time_t value = std::chrono::system_clock::to_time_t(point);
        std::tm* time_info = std::localtime(&value);

        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            point.time_since_epoch()) % 1000;

        std::ostringstream out;
        out << std::put_time(time_info, "%Y-%m-%d %H:%M:%S")
            << '.' << std::setfill('0') << std::setw(3) << ms.count();
        return out.str();
    }

private:
    std::mutex mutex_;
    std::ofstream file_;
    bool has_file_ = false;
};