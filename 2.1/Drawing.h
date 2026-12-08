#pragma once

#include <algorithm>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>
#include "Data.h"

class IRenderer {
public:
    virtual ~IRenderer() = default;
    virtual std::vector<long long> render(Canvas& canvas, const std::vector<RectItem>& rects) const = 0;
    virtual int mode_id() const = 0;
};

static long long draw_rect_cells(Canvas& canvas, const RectItem& rect) {
    if (rect.width <= 0 || rect.height <= 0)
        return 0;
    if (rect.x0 >= canvas.width() || rect.y0 >= canvas.height())
        return 0;

    long long x_end_ll = static_cast<long long>(rect.x0) + static_cast<long long>(rect.width);
    long long y_end_ll = static_cast<long long>(rect.y0) + static_cast<long long>(rect.height);
    if (x_end_ll <= 0 || y_end_ll <= 0)
        return 0;

    int x_start = std::max(0, rect.x0);
    int y_start = std::max(0, rect.y0);
    int x_end = static_cast<int>(std::min<long long>(canvas.width(), x_end_ll));
    int y_end = static_cast<int>(std::min<long long>(canvas.height(), y_end_ll));

    long long touched = 0;
    for (int y = y_start; y < y_end; ++y) {
        for (int x = x_start; x < x_end; ++x) {
            canvas.try_apply_rect(x, y, rect);
            ++touched;
        }
    }
    return touched;
}

class SingleThreadRenderer : public IRenderer {
public:
    int mode_id() const override {
        return 1;
    }

    std::vector<long long> render(Canvas& canvas, const std::vector<RectItem>& rects) const override {
        long long ops = 0;
        for (const auto& rect : rects) {
            ops += draw_rect_cells(canvas, rect);
        }
        return {ops};
    }
};

class UnsynchronizedThreadRenderer : public IRenderer {
public:
    explicit UnsynchronizedThreadRenderer(int thread_count) : thread_count_(thread_count) {
        if (thread_count_ < 1)
            throw std::invalid_argument("Число потоков должно быть >= 1");
    }

    int mode_id() const override {
        return 2;
    }

    std::vector<long long> render(Canvas& canvas, const std::vector<RectItem>& rects) const override {
        std::vector<long long> per_thread(static_cast<size_t>(thread_count_), 0);
        std::vector<std::thread> workers;
        workers.reserve(static_cast<size_t>(thread_count_));

        for (int t = 0; t < thread_count_; ++t) {
            workers.emplace_back([&, t]() {
                long long local_ops = 0;
                for (size_t i = static_cast<size_t>(t); i < rects.size();
                     i += static_cast<size_t>(thread_count_)) {
                    local_ops += draw_rect_cells(canvas, rects[i]);
                }
                per_thread[static_cast<size_t>(t)] = local_ops;
            });
        }

        for (auto& th : workers) {
            th.join();
        }
        return per_thread;
    }

private:
    int thread_count_;
};

static long long draw_rect_cells_with_mutexes(Canvas& canvas,const RectItem& rect,std::vector<std::mutex>& row_mutexes){
    if (rect.width <= 0 || rect.height <= 0)
        return 0;
    if (rect.x0 >= canvas.width() || rect.y0 >= canvas.height())
        return 0;

    long long x_end_ll = static_cast<long long>(rect.x0) + static_cast<long long>(rect.width);
    long long y_end_ll = static_cast<long long>(rect.y0) + static_cast<long long>(rect.height);
    if (x_end_ll <= 0 || y_end_ll <= 0)
        return 0;

    int x_start = std::max(0, rect.x0);
    int y_start = std::max(0, rect.y0);
    int x_end = static_cast<int>(std::min<long long>(canvas.width(), x_end_ll));
    int y_end = static_cast<int>(std::min<long long>(canvas.height(), y_end_ll));

    long long touched = 0;
    for (int y = y_start; y < y_end; ++y) {
        std::lock_guard<std::mutex> lock(row_mutexes[y]);
        for (int x = x_start; x < x_end; ++x) {
            canvas.try_apply_rect(x, y, rect);
            ++touched;
        }
    }
    return touched;
}

class SynchronizedThreadRenderer : public IRenderer {
public:
    explicit SynchronizedThreadRenderer(int thread_count) : thread_count_(thread_count) {
        if (thread_count_ < 1)
            throw std::invalid_argument("Число потоков должно быть >= 1");
    }

    int mode_id() const override {
        return 3;
    }

    std::vector<long long> render(Canvas& canvas, const std::vector<RectItem>& rects) const override {
        const int height = canvas.height();
        std::vector<std::mutex> row_mutexes(height);

        std::vector<long long> per_thread(static_cast<size_t>(thread_count_), 0);
        std::vector<std::thread> workers;
        workers.reserve(static_cast<size_t>(thread_count_));

        for (int t = 0; t < thread_count_; ++t) {
            workers.emplace_back([&, t]() {
                long long local_ops = 0;
                for (size_t i = static_cast<size_t>(t); i < rects.size();
                     i += static_cast<size_t>(thread_count_)) {
                    local_ops += draw_rect_cells_with_mutexes(canvas, rects[i], row_mutexes);
                }
                per_thread[static_cast<size_t>(t)] = local_ops;
            });
        }

        for (auto& th : workers) {
            th.join();
        }
        return per_thread;
    }

private:
    int thread_count_;
};