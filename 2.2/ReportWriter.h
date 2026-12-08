#pragma once

#include "Logger.h"
#include "Types.h"

#include <fstream>
#include <string>

class ReportWriter {
public:
    bool write(const std::string& path, const DispatchSummary& summary) const {
        std::ofstream file(path, std::ios::out | std::ios::trunc);
        if (!file.is_open())
            return false;

        file << "Start: " << Logger::format_time(summary.started_at) << '\n';
        file << "End: " << Logger::format_time(summary.finished_at) << '\n';
        file << "Duration: " << summary.duration.count() << " ms\n\n";

        file << "=== COMPLETION ORDER ===\n";
        for (std::size_t i = 0; i < summary.completion_order.size(); ++i) {
            const CompletionEntry& entry = summary.completion_order[i];
            file << (i + 1) << ". "
                 << entry.id
                 << " | elapsed: " << entry.elapsed_from_start.count() << " ms"
                 << " | launch failed: " << (entry.launch_failed ? "yes" : "no")
                 << " | exit code: " << entry.exit_code << '\n';
        }

        file << "\n=== TASK RESULTS ===\n";
        for (const TaskResult& result : summary.results) {
            file << "\nTask: " << result.id << '\n';
            file << "Program: " << result.program << '\n';
            file << "Start: " << Logger::format_time(result.started_at) << '\n';
            file << "End: " << Logger::format_time(result.finished_at) << '\n';
            file << "Duration: " << result.duration.count() << " ms\n";
            file << "Launch failed: " << (result.launch_failed ? "yes" : "no") << '\n';

            if (result.launch_failed)
                file << "Error: " << result.error_message << '\n';

            file << "Exit code: " << result.exit_code << '\n';
            file << "[STDOUT]\n" << result.stdout_text << '\n';
            file << "[STDERR]\n" << result.stderr_text << '\n';
        }

        return file.good();
    }
};