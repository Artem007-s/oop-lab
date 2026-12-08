#pragma once

#include "Types.h"

#include <boost/asio.hpp>
#include <boost/asio/experimental/awaitable_operators.hpp>
#include <boost/process/v1/async.hpp>
#include <boost/process/v1/async_pipe.hpp>
#include <boost/process/v1/child.hpp>
#include <boost/process/v1/io.hpp>
#include <boost/process/v1/args.hpp>

#include <chrono>
#include <memory>
#include <string>
#include <utility>
using namespace  boost::asio::experimental::awaitable_operators;

class ProcessRunner {
public:
    TaskResult run(const TaskSpec& task) const {
        TaskResult result;
        result.id = task.id;
        result.program = task.program;
        result.started_at = std::chrono::system_clock::now();
        const auto steady_start = std::chrono::steady_clock::now();

        try {
            boost::process::v1::ipstream stdout_stream;
            boost::process::v1::ipstream stderr_stream;

            boost::process::v1::child process(task.program, boost::process::v1::args(task.arguments), boost::process::v1::std_in.close(),
                boost::process::v1::std_out > stdout_stream, boost::process::v1::std_err > stderr_stream);

            result.stdout_text.assign(std::istreambuf_iterator<char>(stdout_stream),std::istreambuf_iterator<char>());
            result.stderr_text.assign(std::istreambuf_iterator<char>(stderr_stream),std::istreambuf_iterator<char>());

            process.wait();
            result.exit_code = process.exit_code();
        }
        catch (const std::exception& error) {
            result.launch_failed = true;
            result.error_message = error.what();
            result.exit_code = -1;
        }

        result.finished_at = std::chrono::system_clock::now();
        result.duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - steady_start);
        return result;
    }

    static boost::asio::awaitable<TaskResult> run_async(boost::asio::io_context& ioc, const TaskSpec& task) {
        TaskResult result;
        result.id = task.id;
        result.program = task.program;
        result.started_at = std::chrono::system_clock::now();
        const auto steady_start = std::chrono::steady_clock::now();

        try {
            boost::asio::process::v1::async_pipe stdout_pipe(ioc);
            boost::asio::process::v1::async_pipe stderr_pipe(ioc);

            int exit_code = -1;
            std::error_code exit_ec;

            auto process = std::make_shared<boost::asio::process::v1::child>(task.program, boost::asio::process::v1::args(task.arguments),
                boost::asio::process::v1::std_in.close(), boost::asio::process::v1::std_out > stdout_pipe,
                boost::asio::process::v1::std_err > stderr_pipe,
                boost::asio::process::v1::on_exit = [&exit_code, &exit_ec](int code, const std::error_code& ec) {
                    exit_code = code;
                    exit_ec = ec;
                },ioc);

            auto read_pipe = [](boost::process::v1::async_pipe& pipe) -> boost::asio::awaitable<std::string> {
                std::string data;
                boost::system::error_code ec;
                co_await boost::asio::async_read(pipe,boost::asio::dynamic_buffer(data),boost::asio::redirect_error(boost::asio::use_awaitable, ec));

                if (ec && ec != boost::asio::error::eof && ec != boost::asio::system::errc::broken_pipe)
                    throw boost::system::system_error(ec);
                co_return data;
            };

            auto [stdout_text, stderr_text] = co_await (read_pipe(stdout_pipe) && read_pipe(stderr_pipe));

            result.stdout_text = std::move(stdout_text);
            result.stderr_text = std::move(stderr_text);

            if (process->running())
                process->wait();
            result.exit_code = process->exit_code();
        }
        catch (const boost::system::system_error& e) {
            result.launch_failed = true;
            result.error_message = std::string("system_error: ") + e.what() + " (" + e.code().message() + ")";
            result.exit_code = -1;
        }
        catch (const std::exception& e) {
            result.launch_failed = true;
            result.error_message = std::string("exception: ") + e.what();
            result.exit_code = -1;
        }
        catch (...) {
            result.launch_failed = true;
            result.error_message = "unknown exception";
            result.exit_code = -1;
        }

        result.finished_at = std::chrono::system_clock::now();
        result.duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - steady_start);
        co_return result;
    }
};