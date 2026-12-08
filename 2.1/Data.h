#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

struct RgbColor {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    bool operator==(const RgbColor& other) const {
        return r == other.r && g == other.g && b == other.b;
    }
};

struct RectItem {
    int index = 0;
    int x0 = 0;
    int y0 = 0;
    int width = 1;
    int height = 1;
    RgbColor color;
    int priority = 0;
};

struct PixelState {
    RgbColor color;
    int priority = 0;
    int rect_index = -1;
};

struct ProgramConfig {
    int width = 400;
    int height = 300;
    RgbColor bg_color{255, 255, 255};
    int mode = 3;
    int threads = 4;
    std::string rects_file;
    int random_count = 0;
    unsigned int seed = 42;
    std::string output_ppm = "result.ppm";
    std::string log_file;
    int query_x = 0;
    int query_y = 0;
};

class Canvas {
public:
    Canvas(int width, int height, RgbColor background): width_(width), height_(height), bg_color_(background) {
        if (width_ <= 0 || height_ <= 0)
            throw std::invalid_argument("Ширина и высота изображения должны быть больше 0");
        PixelState initial;
        initial.color = bg_color_;
        initial.priority = 0;
        initial.rect_index = -1;
        pixels_.assign(static_cast<size_t>(width_) * static_cast<size_t>(height_), initial);
    }

    int width() const {
        return width_;
    }
    int height() const {
        return height_;
    }

    RgbColor background() const {
        return bg_color_;
    }

    bool in_bounds(int x, int y) const {
        return x >= 0 && y >= 0 && x < width_ && y < height_;
    }

    RgbColor color_at(int x, int y) const {
        return pixel_at(x, y).color;
    }

    const PixelState& pixel_at(int x, int y) const {
        if (!in_bounds(x, y))
            throw std::out_of_range("Координаты пикселя выходят за пределы изображения");
        return pixels_[to_index(x, y)];
    }

    void try_apply_rect(int x, int y, const RectItem& rect) {
        if (!in_bounds(x, y))
            return;

        PixelState& current = pixels_[to_index(x, y)];
        if (should_replace(current, rect)) {
            PixelState next;
            next.color = rect.color;
            next.priority = rect.priority;
            next.rect_index = rect.index;
            current = next;
        }
    }

    long long covered_pixels_count() const {
        long long count = 0;
        for (const auto& p : pixels_) {
            if (p.rect_index >= 0) {
                ++count;
            }
        }
        return count;
    }

private:
    size_t to_index(int x, int y) const {
        return static_cast<size_t>(y) * static_cast<size_t>(width_) + static_cast<size_t>(x);
    }

    static bool should_replace(const PixelState& current, const RectItem& rect) {
        if (current.rect_index < 0)
            return true;
        if (rect.priority != current.priority)
            return rect.priority > current.priority;
        return rect.index > current.rect_index;
    }

    int width_;
    int height_;
    RgbColor bg_color_;
    std::vector<PixelState> pixels_;
};