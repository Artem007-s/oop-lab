#pragma once

#include <chrono>
#include <ctime>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "Data.h"
#include "Drawing.h"
#include "Input.h"
struct StageTimer {
    using clock = std::chrono::steady_clock;
    clock::time_point start = clock::now();

    long long elapsed_ms() const {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            clock::now() - start).count();
    }
};

class IImageWriter {
public:
    virtual ~IImageWriter() = default;
    virtual void write_ppm(const Canvas& canvas, const std::string& path) const = 0;
};

class ILogger {
public:
    virtual ~ILogger() = default;
    virtual void log(const std::string& message) = 0;
    virtual void flush() = 0;
};

class PpmFileWriter final : public IImageWriter {
public:
    void write_ppm(const Canvas& canvas, const std::string& path) const override {
        std::ofstream out(path, std::ios::binary);
        if (!out.is_open())
            throw std::runtime_error("Не удалось открыть выходной PPM-файл: " + path);

        out << "P6\n" << canvas.width() << " " << canvas.height() << "\n255\n";
        for (int y = 0; y < canvas.height(); ++y) {
            for (int x = 0; x < canvas.width(); ++x) {
                RgbColor c = canvas.color_at(x, y);
                out.put(static_cast<char>(c.r));
                out.put(static_cast<char>(c.g));
                out.put(static_cast<char>(c.b));
            }
        }
        if (!out.good())
            throw std::runtime_error("Ошибка записи выходного PPM-файла: " + path);
    }
};

class BufferedLogger final : public ILogger {
public:
    explicit BufferedLogger(const std::string& log_file_path = ""): log_file_path_(log_file_path) {}

    void log(const std::string& message) override {
        buffer_.push_back(message);
    }

    void flush() override {
        std::ofstream file_out;
        bool use_file = false;
        if (!log_file_path_.empty()) {
            file_out.open(log_file_path_, std::ios::app);
            use_file = file_out.is_open();
        }

        for (const auto& line : buffer_) {
            std::cout << line << "\n";
            if (use_file) {
                file_out << line << "\n";
            }
        }
        buffer_.clear();
    }

private:
    std::string log_file_path_;
    std::vector<std::string> buffer_;
};

class RunReporter {
public:
    explicit RunReporter(ILogger& logger) : logger_(logger) {}

    void report(const ProgramConfig& cfg, const std::vector<RectItem>& rects, const Canvas& canvas, const std::vector<long long>& per_thread_ops,
                int long long total_ms, int mode_id, std::chrono::system_clock::time_point sys_start,
                std::chrono::system_clock::time_point sys_end){
        RgbColor sampled = canvas.color_at(cfg.query_x, cfg.query_y);

        logger_.log("Start time: " + format_time(sys_start));
        logger_.log("End time: " + format_time(sys_end));
        logger_.log("Duration: " + std::to_string(total_ms) + " ms");
        logger_.log("Mode: " + std::to_string(mode_id) +
                    ", threads: " + std::to_string(per_thread_ops.size()) +
                    ", rectangles: " + std::to_string(rects.size()));

        for (size_t i = 0; i < per_thread_ops.size(); ++i) {
            logger_.log("  Thread " + std::to_string(i) +
                        " touched cells: " + std::to_string(per_thread_ops[i]));
        }

        logger_.log("Result covered pixels: " +
                    std::to_string(canvas.covered_pixels_count()) +
                    ", pixel(" + std::to_string(cfg.query_x) + "," +
                    std::to_string(cfg.query_y) + ") RGB=(" +
                    std::to_string(sampled.r) + "," +
                    std::to_string(sampled.g) + "," +
                    std::to_string(sampled.b) + ")");

        logger_.log("Output PPM: " + cfg.output_ppm);
        logger_.flush();
    }

private:
    static std::string format_time(std::chrono::system_clock::time_point tp) {
        std::time_t tt = std::chrono::system_clock::to_time_t(tp);
        std::string text = std::ctime(&tt);
        if (!text.empty() && text.back() == '\n')
            text.pop_back();
        return text;
    }

    ILogger& logger_;
};

class CompositorApp {
public:
    CompositorApp(const IRectangleSource& source, const IRenderer& renderer, const IImageWriter& writer, ILogger& logger)
    : source_(source), renderer_(renderer), writer_(writer), logger_(logger) {}

    void run(const ProgramConfig& cfg) {
        auto sys_start = std::chrono::system_clock::now();
        StageTimer total_timer;

        std::vector<RectItem> rects = source_.load_rectangles();
        Canvas canvas(cfg.width, cfg.height, cfg.bg_color);

        StageTimer render_timer;
        std::vector<long long> per_thread_ops = renderer_.render(canvas, rects);
        long long render_ms = render_timer.elapsed_ms();

        writer_.write_ppm(canvas, cfg.output_ppm);

        long long total_ms = total_timer.elapsed_ms();
        auto sys_end = std::chrono::system_clock::now();

        RunReporter reporter(logger_);
        reporter.report(cfg, rects, canvas, per_thread_ops,total_ms, renderer_.mode_id(),sys_start, sys_end);
    }

private:
    static long long elapsed_ms(std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
    }

    static std::string format_time(std::chrono::system_clock::time_point tp) {
        std::time_t tt = std::chrono::system_clock::to_time_t(tp);
        std::string text = std::ctime(&tt);
        if (!text.empty() && text.back() == '\n')
            text.pop_back();
        return text;
    }

    const IRectangleSource& source_;
    const IRenderer& renderer_;
    const IImageWriter& writer_;
    ILogger& logger_;
};
