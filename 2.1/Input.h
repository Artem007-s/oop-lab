#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "Data.h"

class IRectangleSource {
public:
    virtual ~IRectangleSource() = default;
    virtual std::vector<RectItem> load_rectangles() const = 0;
};

class FileRectangleSource : public IRectangleSource {
public:
    explicit FileRectangleSource(std::string file_path) : file_path_(std::move(file_path)) {}

    std::vector<RectItem> load_rectangles() const override {
        std::ifstream in(file_path_);
        if (!in.is_open()) {
            throw std::runtime_error("Не удалось открыть файл прямоугольников: " + file_path_);
        }

        std::vector<RectItem> items;
        std::string line;
        int line_no = 0;
        int next_idx = 0;

        while (std::getline(in, line)) {
            ++line_no;
            if (line.empty())
                continue;

            size_t first_non_ws = line.find_first_not_of(" \t\r\n");
            if (first_non_ws == std::string::npos || line[first_non_ws] == '#')
                continue;

            std::istringstream iss(line);
            RectItem rect;
            int r = 0, g = 0, b = 0;
            if (!(iss >> rect.x0 >> rect.y0 >> rect.width >> rect.height >> r >> g >> b >> rect.priority))
                throw std::runtime_error("Ошибка формата в файле '" + file_path_ + "' на строке " + std::to_string(line_no));
            if (rect.width <= 0 || rect.height <= 0)
                throw std::runtime_error("Ширина и высота прямоугольника должны быть > 0 (строка " + std::to_string(line_no) + ")");
            if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
                throw std::runtime_error("Компоненты RGB должны быть в диапазоне 0..255 (строка " + std::to_string(line_no) + ")");

            rect.index = next_idx++;
            rect.color = RgbColor{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)};
            items.push_back(rect);
        }

        return items;
    }
private:
    std::string file_path_;
};

class SeededRandomRectangleSource : public IRectangleSource {
public:
    SeededRandomRectangleSource(int count, unsigned int seed, int canvas_w, int canvas_h): count_(count), seed_(seed), canvas_w_(canvas_w), canvas_h_(canvas_h) {
        if (count_ < 0)
            throw std::invalid_argument("Количество прямоугольников не может быть отрицательным");
    }

    std::vector<RectItem> load_rectangles() const override {
        std::mt19937 rng(seed_);
        std::vector<RectItem> items;
        items.reserve(static_cast<size_t>(count_));

        int max_w = std::max(1, canvas_w_ / 3);
        int max_h = std::max(1, canvas_h_ / 3);
        int margin_x = std::max(1, canvas_w_ / 10);
        int margin_y = std::max(1, canvas_h_ / 10);

        std::uniform_int_distribution<int> x_dist(-margin_x, canvas_w_ + margin_x);
        std::uniform_int_distribution<int> y_dist(-margin_y, canvas_h_ + margin_y);
        std::uniform_int_distribution<int> w_dist(1, max_w);
        std::uniform_int_distribution<int> h_dist(1, max_h);
        std::uniform_int_distribution<int> ch_dist(0, 255);
        std::uniform_int_distribution<int> prio_dist(0, 10);

        for (int i = 0; i < count_; ++i) {
            RectItem rect;
            rect.index = i;
            rect.x0 = x_dist(rng);
            rect.y0 = y_dist(rng);
            rect.width = w_dist(rng);
            rect.height = h_dist(rng);
            rect.color = RgbColor{static_cast<uint8_t>(ch_dist(rng)),static_cast<uint8_t>(ch_dist(rng)),static_cast<uint8_t>(ch_dist(rng))};
            rect.priority = prio_dist(rng);
            items.push_back(rect);
        }

        return items;
    }

private:
    int count_;
    unsigned int seed_;
    int canvas_w_;
    int canvas_h_;
};

class ConfigLoader {
public:
    ProgramConfig load(int argc, char* argv[]) const {
        ProgramConfig cfg;
        std::string config_path;

        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--config") {
                require_value(i, argc, arg);
                config_path = argv[++i];
            }
        }

        if (!config_path.empty())
            apply_config_file(config_path, cfg);

        for (int i = 1; i < argc; ++i) {
            std::string name = argv[i];
            if (name == "--config") {
                ++i;
                continue;
            }
            require_value(i, argc, name);
            std::string val = argv[++i];
            apply_key_value(name, val, cfg);
        }

        if (argc == 1 && config_path.empty()) {
            cfg.random_count = 20;
            cfg.seed = 42;
        }
        if (cfg.log_file.empty())
            cfg.log_file = "logi.log";
        validate(cfg);
        return cfg;
    }

private:
    static void require_value(int idx, int argc, const std::string& flag) {
        if (idx + 1 >= argc)
            throw std::invalid_argument("Не указано значение для параметра " + flag);
    }

    static RgbColor parse_rgb(const std::string& text) {
        int r = 0, g = 0, b = 0;
        if (std::sscanf(text.c_str(), "%d,%d,%d", &r, &g, &b) != 3)
            throw std::invalid_argument("Цвет должен иметь формат R,G,B: " + text);
        if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
            throw std::invalid_argument("Значения R, G, B должны быть в диапазоне 0..255");
        return RgbColor{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)};
    }

    static void parse_xy(const std::string& text, int& x, int& y) {
        if (std::sscanf(text.c_str(), "%d,%d", &x, &y) != 2)
            throw std::invalid_argument("Координаты пикселя должны иметь формат X,Y: " + text);
    }

    static void apply_key_value(const std::string& key, const std::string& val, ProgramConfig& cfg) {
        if (key == "--width") cfg.width = std::stoi(val);
        else if (key == "--height") cfg.height = std::stoi(val);
        else if (key == "--bg") cfg.bg_color = parse_rgb(val);
        else if (key == "--mode") cfg.mode = std::stoi(val);
        else if (key == "--threads") cfg.threads = std::stoi(val);
        else if (key == "--rects") cfg.rects_file = val;
        else if (key == "--random") cfg.random_count = std::stoi(val);
        else if (key == "--seed") cfg.seed = static_cast<unsigned int>(std::stoul(val));
        else if (key == "--out") cfg.output_ppm = val;
        else if (key == "--log") cfg.log_file = val;
        else if (key == "--pixel") parse_xy(val, cfg.query_x, cfg.query_y);
        else throw std::invalid_argument("Неизвестный параметр: " + key);
    }

    static void apply_config_file(const std::string& path, ProgramConfig& cfg) {
        std::ifstream in(path);
        if (!in.is_open())
            throw std::runtime_error("Не удалось открыть конфигурационный файл: " + path);

        std::string line;
        int line_no = 0;
        while (std::getline(in, line)) {
            ++line_no;
            size_t pos = line.find_first_not_of(" \t\r\n");
            if (pos == std::string::npos || line[pos] == '#')
                continue;

            size_t eq = line.find('=', pos);

            if (eq == std::string::npos)
                throw std::runtime_error("Неверная строка конфига " + std::to_string(line_no));

            std::string key = trim(line.substr(pos, eq - pos));
            std::string val = trim(line.substr(eq + 1));

            if (!key.empty() && key.rfind("--", 0) != 0)
                key = "--" + key;
            apply_key_value(key, val, cfg);
        }
    }

    static std::string trim(const std::string& s) {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos)
            return "";
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    static void validate(const ProgramConfig& cfg) {
        if (cfg.width <= 0 || cfg.height <= 0)
            throw std::invalid_argument("Ширина и высота должны быть положительными");
        if (cfg.mode < 1 || cfg.mode > 3)
            throw std::invalid_argument("Режим должен быть 1, 2 или 3");
        if (cfg.threads < 1)
            throw std::invalid_argument("Количество потоков должно быть >= 1");
        if (cfg.output_ppm.empty())
            throw std::invalid_argument("Не указан путь к выходному PPM-файлу");
        if (cfg.rects_file.empty() && cfg.random_count <= 0)
            throw std::invalid_argument("Укажите --rects <файл> или --random <число > 0>");
    }
};
