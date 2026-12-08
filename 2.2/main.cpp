#include "Dispatcher.h"
#include "ReportWriter.h"
#include "Types.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

TaskSpec parse_task(const std::string& value) {
    std::stringstream input(value);

    std::string id;
    std::string program;
    std::string arguments;

    if (!std::getline(input, id, '|') || !std::getline(input, program, '|')) {
        throw std::invalid_argument(
            "Неверный формат задачи. Используйте id|program|arg1,arg2"
        );
    }

    std::getline(input, arguments);

    if (id.empty() || program.empty())
        throw std::invalid_argument("ID и путь к программе не должны быть пустыми");

    TaskSpec task;
    task.id = id;
    task.program = program;

    std::stringstream args_stream(arguments);
    std::string argument;
    while (std::getline(args_stream, argument, ',')) {
        if (!argument.empty())
            task.arguments.push_back(argument);
    }
    return task;
}

bool parse_arguments(int argc, char* argv[], RunConfig& config) {
    try {
        for (int i = 1; i < argc; ++i) {
            std::string option = argv[i];

            if (option == "--mode" && i + 1 < argc) {
                std::string mode = argv[++i];
                if (mode == "sync") {
                    config.asynchronous = false;
                } else if (mode == "async") {
                    config.asynchronous = true;
                } else {
                    throw std::invalid_argument("Режим должен быть sync или async");
                }
            } else if (option == "--max-concurrent" && i + 1 < argc) {
                int value = std::stoi(argv[++i]);
                if (value < 1) {
                    throw std::invalid_argument("Количество процессов должно быть больше нуля");
                }
                config.max_concurrent = static_cast<std::size_t>(value);
            } else if (option == "--log" && i + 1 < argc) {
                config.log_path = argv[++i];
            } else if (option == "--report" && i + 1 < argc) {
                config.report_path = argv[++i];
            } else if (option == "--task" && i + 1 < argc) {
                config.tasks.push_back(parse_task(argv[++i]));
            } else {
                throw std::invalid_argument("Неизвестный параметр: " + option);
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "Ошибка аргументов: " << error.what() << '\n';
        return false;
    }

    if (config.tasks.empty()) {
        std::cerr << "Не добавлено ни одной задачи.\n";
        return false;
    }

    return true;
}

int run_worker(int argc, char* argv[]) {
    const int sleep_ms     = argc > 2 ? std::atoi(argv[2]) : 0;
    const int stdout_count = argc > 3 ? std::atoi(argv[3]) : 1;
    const int stderr_count = argc > 4 ? std::atoi(argv[4]) : 0;
    const int exit_code    = argc > 5 ? std::atoi(argv[5]) : 0;

    if (sleep_ms > 0)
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));

    for (int i = 0; i < stdout_count; ++i)
        std::cout << "stdout line " << i << '\n';

    for (int i = 0; i < stderr_count; ++i)
        std::cerr << "stderr line " << i << '\n';

    return exit_code;
}


int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "--worker")
        return run_worker(argc, argv);

    RunConfig config;
    if (!parse_arguments(argc, argv, config))
        return 1;

    Logger logger(config.log_path);
    if (!logger.is_ready()) {
        std::cerr << "Не удалось открыть файл журнала.\n";
        return 1;
    }

    Dispatcher dispatcher(logger);
    DispatchSummary summary;

    if (config.asynchronous)
        summary = dispatcher.run_async(config.tasks, config.max_concurrent);
    else
        summary = dispatcher.run_sync(config.tasks);

    ReportWriter writer;
    if (!writer.write(config.report_path, summary)) {
        std::cerr << "Не удалось записать отчёт: " << config.report_path << '\n';
        return 1;
    }

    return 0;
}


// ./dispatcher --mode async --max-concurrent 16 --report report.txt --log log.txt \
//   --task "t1|./dispatcher|--worker,200,2,1,0" \
//   --task "t2|./dispatcher|--worker,300,1,0,0" \
//   --task "t3|./dispatcher|--worker,400,1,0,0" \
//   --task "t4|./dispatcher|--worker,400,1,0,0" \
// --task "t5|./dispatcher|--worker,200,2,1,0" \
// --task "t6|./dispatcher|--worker,300,1,0,0" \
// --task "t7|./dispatcher|--worker,400,1,0,0" \
// --task "t8|./dispatcher|--worker,400,1,0,0" \
// --task "t9|./dispatcher|--worker,200,2,1,0" \
// --task "t10|./dispatcher|--worker,300,1,0,0" \
// --task "t11|./dispatcher|--worker,400,1,0,0" \
// --task "t12|./dispatcher|--worker,400,1,0,0" \
// --task "t13|./dispatcher|--worker,200,2,1,0" \
// --task "t14|./dispatcher|--worker,300,1,0,0" \
// --task "t15|./dispatcher|--worker,400,1,0,0" \
// --task "t16|./dispatcher|--worker,400,1,0,0"



// ./test_dispatcher


// ./dispatcher --mode async --max-concurrent 100 --report report.txt --log log.txt \
//   --task "t1|./dispatcher|--worker,200,2,1,0" \
//   --task "t2|./dispatcher|--worker,300,1,0,0" \
//   --task "t3|./dispatcher|--worker,400,1,0,0" \
//   --task "t4|./dispatcher|--worker,400,1,0,0" \
//   --task "t5|./dispatcher|--worker,200,2,1,0" \
//   --task "t6|./dispatcher|--worker,300,1,0,0" \
//   --task "t7|./dispatcher|--worker,400,1,0,0" \
//   --task "t8|./dispatcher|--worker,400,1,0,0" \
//   --task "t9|./dispatcher|--worker,200,2,1,0" \
//   --task "t10|./dispatcher|--worker,300,1,0,0" \
//   --task "t11|./dispatcher|--worker,400,1,0,0" \
//   --task "t12|./dispatcher|--worker,400,1,0,0" \
//   --task "t13|./dispatcher|--worker,200,2,1,0" \
//   --task "t14|./dispatcher|--worker,300,1,0,0" \
//   --task "t15|./dispatcher|--worker,400,1,0,0" \
//   --task "t16|./dispatcher|--worker,400,1,0,0" \
//   --task "t17|./dispatcher|--worker,200,2,1,0" \
//   --task "t18|./dispatcher|--worker,300,1,0,0" \
//   --task "t19|./dispatcher|--worker,400,1,0,0" \
//   --task "t20|./dispatcher|--worker,400,1,0,0" \
//   --task "t21|./dispatcher|--worker,200,2,1,0" \
//   --task "t22|./dispatcher|--worker,300,1,0,0" \
//   --task "t23|./dispatcher|--worker,400,1,0,0" \
//   --task "t24|./dispatcher|--worker,400,1,0,0" \
//   --task "t25|./dispatcher|--worker,200,2,1,0" \
//   --task "t26|./dispatcher|--worker,300,1,0,0" \
//   --task "t27|./dispatcher|--worker,400,1,0,0" \
//   --task "t28|./dispatcher|--worker,400,1,0,0" \
//   --task "t29|./dispatcher|--worker,200,2,1,0" \
//   --task "t30|./dispatcher|--worker,300,1,0,0" \
//   --task "t31|./dispatcher|--worker,400,1,0,0" \
//   --task "t32|./dispatcher|--worker,400,1,0,0" \
//   --task "t33|./dispatcher|--worker,200,2,1,0" \
//   --task "t34|./dispatcher|--worker,300,1,0,0" \
//   --task "t35|./dispatcher|--worker,400,1,0,0" \
//   --task "t36|./dispatcher|--worker,400,1,0,0" \
//   --task "t37|./dispatcher|--worker,200,2,1,0" \
//   --task "t38|./dispatcher|--worker,300,1,0,0" \
//   --task "t39|./dispatcher|--worker,400,1,0,0" \
//   --task "t40|./dispatcher|--worker,400,1,0,0" \
//   --task "t41|./dispatcher|--worker,200,2,1,0" \
//   --task "t42|./dispatcher|--worker,300,1,0,0" \
//   --task "t43|./dispatcher|--worker,400,1,0,0" \
//   --task "t44|./dispatcher|--worker,400,1,0,0" \
//   --task "t45|./dispatcher|--worker,200,2,1,0" \
//   --task "t46|./dispatcher|--worker,300,1,0,0" \
//   --task "t47|./dispatcher|--worker,400,1,0,0" \
//   --task "t48|./dispatcher|--worker,400,1,0,0" \
//   --task "t49|./dispatcher|--worker,200,2,1,0" \
//   --task "t50|./dispatcher|--worker,300,1,0,0" \
//   --task "t51|./dispatcher|--worker,400,1,0,0" \
//   --task "t52|./dispatcher|--worker,400,1,0,0" \
//   --task "t53|./dispatcher|--worker,200,2,1,0" \
//   --task "t54|./dispatcher|--worker,300,1,0,0" \
//   --task "t55|./dispatcher|--worker,400,1,0,0" \
//   --task "t56|./dispatcher|--worker,400,1,0,0" \
//   --task "t57|./dispatcher|--worker,200,2,1,0" \
//   --task "t58|./dispatcher|--worker,300,1,0,0" \
//   --task "t59|./dispatcher|--worker,400,1,0,0" \
//   --task "t60|./dispatcher|--worker,400,1,0,0" \
//   --task "t61|./dispatcher|--worker,200,2,1,0" \
//   --task "t62|./dispatcher|--worker,300,1,0,0" \
//   --task "t63|./dispatcher|--worker,400,1,0,0" \
//   --task "t64|./dispatcher|--worker,400,1,0,0" \
//   --task "t65|./dispatcher|--worker,200,2,1,0" \
//   --task "t66|./dispatcher|--worker,300,1,0,0" \
//   --task "t67|./dispatcher|--worker,400,1,0,0" \
//   --task "t68|./dispatcher|--worker,400,1,0,0" \
//   --task "t69|./dispatcher|--worker,200,2,1,0" \
//   --task "t70|./dispatcher|--worker,300,1,0,0" \
//   --task "t71|./dispatcher|--worker,400,1,0,0" \
//   --task "t72|./dispatcher|--worker,400,1,0,0" \
//   --task "t73|./dispatcher|--worker,200,2,1,0" \
//   --task "t74|./dispatcher|--worker,300,1,0,0" \
//   --task "t75|./dispatcher|--worker,400,1,0,0" \
//   --task "t76|./dispatcher|--worker,400,1,0,0" \
//   --task "t77|./dispatcher|--worker,200,2,1,0" \
//   --task "t78|./dispatcher|--worker,300,1,0,0" \
//   --task "t79|./dispatcher|--worker,400,1,0,0" \
//   --task "t80|./dispatcher|--worker,400,1,0,0" \
//   --task "t81|./dispatcher|--worker,200,2,1,0" \
//   --task "t82|./dispatcher|--worker,300,1,0,0" \
//   --task "t83|./dispatcher|--worker,400,1,0,0" \
//   --task "t84|./dispatcher|--worker,400,1,0,0" \
//   --task "t85|./dispatcher|--worker,200,2,1,0" \
//   --task "t86|./dispatcher|--worker,300,1,0,0" \
//   --task "t87|./dispatcher|--worker,400,1,0,0" \
//   --task "t88|./dispatcher|--worker,400,1,0,0" \
//   --task "t89|./dispatcher|--worker,200,2,1,0" \
//   --task "t90|./dispatcher|--worker,300,1,0,0" \
//   --task "t91|./dispatcher|--worker,400,1,0,0" \
//   --task "t92|./dispatcher|--worker,400,1,0,0" \
//   --task "t93|./dispatcher|--worker,200,2,1,0" \
//   --task "t94|./dispatcher|--worker,300,1,0,0" \
//   --task "t95|./dispatcher|--worker,400,1,0,0" \
//   --task "t96|./dispatcher|--worker,400,1,0,0" \
//   --task "t97|./dispatcher|--worker,200,2,1,0" \
//   --task "t98|./dispatcher|--worker,300,1,0,0" \
//   --task "t99|./dispatcher|--worker,400,1,0,0" \
//   --task "t100|./dispatcher|--worker,400,1,0,0"