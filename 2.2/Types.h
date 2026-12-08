#pragma once

#include <chrono>
#include <string>
#include <vector>

struct TaskSpec {
    std::string id;
    std::string program;
    std::vector<std::string> arguments;
};

struct TaskResult {
    std::string id;
    std::string program;

    bool launch_failed = false;
    std::string error_message;
    int exit_code = -1;

    std::string stdout_text;
    std::string stderr_text;

    std::chrono::system_clock::time_point started_at;
    std::chrono::system_clock::time_point finished_at;
    std::chrono::milliseconds duration{0};
};

struct CompletionEntry {
    std::string id;
    bool launch_failed = false;
    int exit_code = -1;
    std::chrono::milliseconds elapsed_from_start{0};
};

struct DispatchSummary {
    std::chrono::system_clock::time_point started_at;
    std::chrono::system_clock::time_point finished_at;
    std::chrono::milliseconds duration{0};

    std::vector<TaskResult> results;
    std::vector<CompletionEntry> completion_order;
};

struct RunConfig {
    bool asynchronous = true;
    std::size_t max_concurrent = 2;
    std::string log_path;
    std::string report_path = "report.txt";
    std::vector<TaskSpec> tasks;
};