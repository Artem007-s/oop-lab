#include "Dispatcher.h"
#include "ReportWriter.h"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>


TaskSpec make_worker(const std::string& executable, const std::string& id, int sleep_ms, int stdout_count, int stderr_count,int exit_code) {
    return {id, executable,{ "--worker", std::to_string(sleep_ms), std::to_string(stdout_count), std::to_string(stderr_count),
            std::to_string(exit_code)}
    };
}

// Пустой список задач при пустом векторе tasks и results, и completion_order
void test_empty_list() {
    Logger logger;
    Dispatcher dispatcher(logger);

    auto sync_result = dispatcher.run_sync({});
    assert(sync_result.results.empty());
    assert(sync_result.completion_order.empty());

    auto async_result = dispatcher.run_async({}, 2);
    assert(async_result.results.empty());
    assert(async_result.completion_order.empty());
}

// Программа не существует
void test_missing_program() {
    Logger logger;
    Dispatcher dispatcher(logger);

    std::vector<TaskSpec> tasks = {
        {"missing", "file_that_does_not_exist_12345", {}}
    };

    auto result = dispatcher.run_async(tasks, 1);

    assert(result.results.size() == 1);
    assert(result.results[0].launch_failed);
    assert(result.results[0].exit_code == -1);
}

// Ненулевой код возврата + пустой вывод
void test_nonzero_exit(const std::string& executable) {
    Logger logger;
    Dispatcher dispatcher(logger);

    std::vector<TaskSpec> tasks = {
        make_worker(executable, "exit_7", 0, 0, 0, 7)
    };

    auto result = dispatcher.run_async(tasks, 1);

    assert(result.results.size() == 1);
    assert(!result.results[0].launch_failed);
    assert(result.results[0].exit_code == 7);
    assert(result.results[0].stdout_text.empty());
    assert(result.results[0].stderr_text.empty());
}

// Большой объём stdout и stderr
void test_large_output(const std::string& executable) {
    Logger logger;
    Dispatcher dispatcher(logger);

    std::vector<TaskSpec> tasks = {
        make_worker(executable, "large", 0, 12000, 12000, 0)
    };

    auto result = dispatcher.run_async(tasks, 1);

    assert(result.results.size() == 1);
    assert(!result.results[0].launch_failed);
    assert(result.results[0].exit_code == 0);
    assert(result.results[0].stdout_text.find("stdout line 11999") != std::string::npos);
    assert(result.results[0].stderr_text.find("stderr line 11999") != std::string::npos);
}

// Ограничение числа одновременных процессов работает. Проверяет что три задачи по 300 мс. С max_concurrent=1 суммарное время заметно больше, чем с max_concurrent=3
void test_parallel_limit(const std::string& executable) {
    Logger logger;
    Dispatcher dispatcher(logger);

    std::vector<TaskSpec> tasks = {
        make_worker(executable, "one",   300, 0, 0, 0),
        make_worker(executable, "two",   300, 0, 0, 0),
        make_worker(executable, "three", 300, 0, 0, 0)
    };

    auto serial   = dispatcher.run_async(tasks, 1);
    auto parallel = dispatcher.run_async(tasks, 3);

    assert(serial.results.size() == 3);
    assert(parallel.results.size() == 3);
    assert(serial.duration > parallel.duration);
}

// Ошибка записи отчёта
void test_report_error() {
    Logger logger;
    Dispatcher dispatcher(logger);
    auto summary = dispatcher.run_sync({});

    ReportWriter writer;
    assert(!writer.write("missing_directory/report.txt", summary));
}

// Содержимое отчёта корректное
void test_report_content(const std::string& executable) {
    Logger logger;
    Dispatcher dispatcher(logger);

    std::vector<TaskSpec> tasks = {
        make_worker(executable, "report_task", 0, 2, 1, 0)
    };

    auto summary = dispatcher.run_sync(tasks);

    const std::string path = "test_report.txt";
    ReportWriter writer;
    assert(writer.write(path, summary));

    std::ifstream file(path);
    assert(file.is_open());

    std::string content{
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>{}
    };

    file.close();
    std::remove(path.c_str());

    assert(content.find("COMPLETION ORDER") != std::string::npos);
    assert(content.find("stdout line 1") != std::string::npos);
    assert(content.find("stderr line 0") != std::string::npos);
}

// проверка порядка завершения в async журнал завершений отражает реальный порядок окончания процессов, а не порядок запуска
void test_completion_order(const std::string& executable) {
    Logger logger;
    Dispatcher dispatcher(logger);

    std::vector<TaskSpec> tasks = {
        make_worker(executable, "long",  400, 0, 0, 0),
        make_worker(executable, "short",  50, 0, 0, 0)
    };

    auto result = dispatcher.run_async(tasks, 2);

    assert(result.completion_order.size() == 2);
    assert(result.completion_order[0].id == "short");
    assert(result.completion_order[1].id == "long");
}

// Частичный провал ошибка одного процесса не ломает остальные
void test_partial_failure(const std::string& executable) {
    Logger logger;
    Dispatcher dispatcher(logger);

    std::vector<TaskSpec> tasks = {
        make_worker(executable, "ok1", 50, 1, 0, 0),
        {"bad", "file_does_not_exist", {}},
        make_worker(executable, "ok2", 50, 1, 0, 0)
    };

    auto result = dispatcher.run_async(tasks, 3);

    assert(result.results.size() == 3);

    assert(!result.results[0].launch_failed);
    assert(result.results[0].exit_code == 0);

    assert(result.results[1].launch_failed);
    assert(result.results[1].exit_code == -1);

    assert(!result.results[2].launch_failed);
    assert(result.results[2].exit_code == 0);

    assert(result.completion_order.size() == 3);
}

int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "--worker") {
        const int sleep_ms     = argc > 2 ? std::stoi(argv[2]) : 0;
        const int stdout_count = argc > 3 ? std::stoi(argv[3]) : 1;
        const int stderr_count = argc > 4 ? std::stoi(argv[4]) : 0;
        const int exit_code    = argc > 5 ? std::stoi(argv[5]) : 0;

        if (sleep_ms > 0)
            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));

        for (int i = 0; i < stdout_count; ++i) {
            std::cout << "stdout line " << i << '\n';
        }
        for (int i = 0; i < stderr_count; ++i) {
            std::cerr << "stderr line " << i << '\n';
        }
        return exit_code;
    }

    const std::string executable = argv[0];

    std::cout << "TEST 1\n";
    test_empty_list();

    std::cout << "TEST 2\n";
    test_missing_program();

    std::cout << "TEST 3\n";
    test_nonzero_exit(executable);

    std::cout << "TEST 4\n";
    test_large_output(executable);

    std::cout << "TEST 5\n";
    test_parallel_limit(executable);

    std::cout << "TEST 6\n";
    test_report_error();

    std::cout << "TEST 7\n";
    test_report_content(executable);

    std::cout << "TEST 8\n";
    test_completion_order(executable);

    std::cout << "TEST 9\n";
    test_partial_failure(executable);

    std::cout << "\nВсе тесты пройдены.\n";
    return 0;
}
