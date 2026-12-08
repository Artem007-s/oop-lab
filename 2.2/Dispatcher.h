#pragma once

#include "Logger.h"
#include "ProcessRunner.h"
#include "Types.h"

#include <boost/asio.hpp>
#include <boost/asio/experimental/awaitable_operators.hpp>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>


class Dispatcher {
public:
    explicit Dispatcher(Logger& logger) : logger_(logger) {}

    DispatchSummary run_sync(const std::vector<TaskSpec>& tasks) {
        DispatchSummary summary;
        summary.started_at = std::chrono::system_clock::now();
        const auto steady_start = std::chrono::steady_clock::now();

        logger_.log("[SYNC] Start: " + Logger::format_time(summary.started_at));

        ProcessRunner runner;
        for (const TaskSpec& task : tasks) {
            TaskResult result = runner.run(task);

            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - steady_start);

            summary.completion_order.push_back({result.id, result.launch_failed, result.exit_code, elapsed});

            log_completion(result, summary.completion_order.size(), elapsed);
            summary.results.push_back(std::move(result));
        }

        finish_summary(summary, steady_start, "[SYNC]");
        return summary;
    }

    DispatchSummary run_async(const std::vector<TaskSpec>& tasks, std::size_t max_concurrent) {
        DispatchSummary summary;
        summary.started_at = std::chrono::system_clock::now();
        const auto steady_start = std::chrono::steady_clock::now();

        logger_.log("[ASYNC] Start: " + Logger::format_time(summary.started_at));

        if (tasks.empty()) {
            finish_summary(summary, steady_start, "[ASYNC]");
            return summary;
        }

        summary.results.resize(tasks.size());

        boost::asio::io_context ioc;
        auto work_guard = boost::asio::make_work_guard(ioc);

        std::mutex queue_mutex;
        std::deque<std::size_t> task_queue;
        for (std::size_t i = 0; i < tasks.size(); ++i)
            task_queue.push_back(i);

        std::mutex summary_mutex;
        std::size_t completed = 0;
        std::condition_variable done_cv;

        const std::size_t worker_count = std::max<std::size_t>(1, std::min(max_concurrent, tasks.size()));

        auto runner = [&]() -> boost::asio::awaitable<void> {
            while (true) {
                std::size_t idx = 0;
                {
                    std::lock_guard lock(queue_mutex);
                    if (task_queue.empty())
                        co_return;
                    idx = task_queue.front();
                    task_queue.pop_front();
                }

                TaskResult result = co_await ProcessRunner::run_async(ioc, tasks[idx]);

                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - steady_start);

                std::size_t order_number = 0;
                {
                    std::lock_guard lock(summary_mutex);
                    summary.results[idx] = result;
                    summary.completion_order.push_back({result.id, result.launch_failed, result.exit_code, elapsed});
                    ++completed;
                    order_number = completed;
                }

                log_completion(result, order_number, elapsed);

                if (completed == tasks.size()) {
                    work_guard.reset();
                    done_cv.notify_one();
                }
            }
        };

        for (std::size_t i = 0; i < worker_count; ++i) {
             boost::asio::co_spawn(ioc, runner(), boost::asio::detached);
        }

        std::thread io_thread([&] { ioc.run(); });

        {
            std::unique_lock lock(summary_mutex);
            done_cv.wait(lock, [&] { return completed == tasks.size(); });
        }

        io_thread.join();

        finish_summary(summary, steady_start, "[ASYNC]");
        return summary;
    }

private:
    void log_completion(const TaskResult& result, std::size_t order_number,std::chrono::milliseconds elapsed) {
        std::string message = "Task " + result.id +" finished (#" + std::to_string(order_number) + ")" + " at +" + std::to_string(elapsed.count()) + " ms";

        if (result.launch_failed)
            message += " | launch error: " + result.error_message;
        else
            message += " | exit code: " + std::to_string(result.exit_code);

        logger_.log(message);
    }

    void finish_summary(DispatchSummary& summary, std::chrono::steady_clock::time_point steady_start, const std::string& mode) {
        summary.finished_at = std::chrono::system_clock::now();
        summary.duration = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - steady_start);
        logger_.log(mode + " End: " + Logger::format_time(summary.finished_at));
        logger_.log(mode + " Duration: " + std::to_string(summary.duration.count()) + " ms");
    }

    Logger& logger_;
};