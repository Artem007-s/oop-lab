#include <cassert>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "App.h"
#include "Data.h"
#include "Drawing.h"
#include "Input.h"

void expect_invalid_argument(const std::function<void()>& fn) {
    try {
        fn();
        assert(false && "Ожидаемое std::invalid_argument не было выброшено");
    } catch (const std::invalid_argument&) {
    } catch (...) {
        assert(false && "Выброшено исключение неожиданного типа");
    }
}

void expect_runtime_error(const std::function<void()>& fn) {
    try {
        fn();
        assert(false && "Ожидаемое std::runtime_error не было выброшено");
    } catch (const std::runtime_error&) {
    } catch (...) {
        assert(false && "Выброшено исключение неожиданного типа");
    }
}

void expect_out_of_range(const std::function<void()>& fn) {
    try {
        fn();
        assert(false && "Ожидаемое std::out_of_range не было выброшено");
    } catch (const std::out_of_range&) {
    } catch (...) {
        assert(false && "Выброшено исключение неожиданного типа");
    }
}

void write_temp_file(const std::string& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    assert(out.is_open());
    out << content;
    assert(out.good());
}

std::vector<char> read_temp_bytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    assert(in.is_open());
    return std::vector<char>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

std::string read_temp_text(const std::string& path) {
    std::ifstream in(path);
    assert(in.is_open());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}


// проверка, что сanvas отказывается создавать изображение с нулевой или отрицательной шириной/высотой
void test_01_canvas_invalid_dimensions() {
    expect_invalid_argument([]() { Canvas(0, 10, RgbColor{0, 0, 0}); });
    expect_invalid_argument([]() { Canvas(10, 0, RgbColor{0, 0, 0}); });
    expect_invalid_argument([]() { Canvas(-3, 5, RgbColor{0, 0, 0}); });
    expect_invalid_argument([]() { Canvas(-1, -1, RgbColor{0, 0, 0}); });
}

// проверка корректности ф-ии in_bounds на углах и за пределами, а также что пустой холст не считает покрытых пикселей
// и выбрасывает out_of_range при обращении за границы.
void test_02_canvas_coordinate_bounds_and_background() {
    Canvas c(4, 3, RgbColor{10, 20, 30});

    assert(c.in_bounds(0, 0));
    assert(c.in_bounds(3, 2));
    assert(!c.in_bounds(-1, 0));
    assert(!c.in_bounds(0, -1));
    assert(!c.in_bounds(4, 0));
    assert(!c.in_bounds(0, 3));
    assert(c.covered_pixels_count() == 0);

    assert((c.color_at(0, 0) == RgbColor{10, 20, 30}));
    assert((c.color_at(3, 2) == RgbColor{10, 20, 30}));

    expect_out_of_range([&]() { (void)c.color_at(4, 0); });
    expect_out_of_range([&]() { (void)c.pixel_at(0, -1); });
    expect_out_of_range([&]() { (void)c.pixel_at(-1, 0); });
    expect_out_of_range([&]() { (void)c.pixel_at(0, 3); });
}

// Проверяем правило приоритета: меньший приоритет не перекрывает уже установленный пиксель с большим приоритетом.
void test_03_canvas_lower_priority_does_not_overwrite() {
    Canvas c(4, 3, RgbColor{10, 20, 30});
    RectItem r0{0, 1, 1, 2, 2, RgbColor{100, 0, 0}, 5};

    for (int y = 1; y <= 2; ++y) {
        for (int x = 1; x <= 2; ++x) {
            c.try_apply_rect(x, y, r0);
        }
    }
    assert(c.covered_pixels_count() == 4);

    RectItem r_low_prio{1, 1, 1, 1, 1, RgbColor{200, 200, 200}, 2};
    c.try_apply_rect(1, 1, r_low_prio);

    assert((c.color_at(1, 1) == RgbColor{100, 0, 0}));
    assert(c.covered_pixels_count() == 4);

    // Согласованность цвет, priority и rect_index должны принадлежать одному и тому же прямоугольнику.
    const PixelState& ps = c.pixel_at(1, 1);
    assert(ps.priority == 5);
    assert(ps.rect_index == 0);
}

// проверка, что при равном приоритете побеждает прямоугольник с большим index
void test_04_canvas_equal_priority_higher_index_wins() {
    Canvas c(4, 3, RgbColor{10, 20, 30});
    RectItem r0{0, 1, 1, 2, 2, RgbColor{100, 0, 0}, 5};

    for (int y = 1; y <= 2; ++y) {
        for (int x = 1; x <= 2; ++x) {
            c.try_apply_rect(x, y, r0);
        }
    }

    RectItem r_tie_win{2, 1, 1, 1, 1, RgbColor{0, 255, 0}, 5};
    c.try_apply_rect(1, 1, r_tie_win);

    assert((c.color_at(1, 1) == RgbColor{0, 255, 0}));
    assert(c.covered_pixels_count() == 4);

    const PixelState& ps = c.pixel_at(1, 1);
    assert(ps.priority == 5);
    assert(ps.rect_index == 2);
}

// проверка обратной ситуации: при равном приоритете меньший index НЕ перезаписывает уже установленный пиксель.
void test_05_canvas_equal_priority_lower_index_loses() {
    Canvas c(4, 3, RgbColor{10, 20, 30});
    RectItem r_later{5, 1, 1, 1, 1, RgbColor{0, 0, 255}, 5};
    RectItem r_earlier{2, 1, 1, 1, 1, RgbColor{255, 255, 0}, 5};

    c.try_apply_rect(1, 1, r_later);
    c.try_apply_rect(1, 1, r_earlier);

    assert((c.color_at(1, 1) == RgbColor{0, 0, 255}));

    const PixelState& ps = c.pixel_at(1, 1);
    assert(ps.priority == 5);
    assert(ps.rect_index == 5);
}

// Проверяем, что прямоугольник с отрицательным приоритетом всё равно перекрывает пустой фон
void test_06_canvas_negative_priority_over_background() {
    Canvas c(3, 3, RgbColor{255, 255, 255});
    RectItem r_neg{0, 0, 0, 2, 2, RgbColor{77, 88, 99}, -10};
    c.try_apply_rect(0, 0, r_neg);

    assert((c.color_at(0, 0) == RgbColor{77, 88, 99}));
    assert(c.covered_pixels_count() == 1);

    const PixelState& ps = c.pixel_at(0, 0);
    assert(ps.priority == -10);
    assert(ps.rect_index == 0);
}

// Проверяем поведение при запуске без аргументов должен включиться режим random с count=20 и seed=42.
void test_07_config_default_empty_args() {
    ConfigLoader loader;
    char arg0[] = "compositor";
    char* argv_empty[] = {arg0};
    ProgramConfig def_cfg = loader.load(1, argv_empty);

    assert(def_cfg.random_count == 20);
    assert(def_cfg.seed == 42);
    assert(def_cfg.mode == 3);
    assert(def_cfg.threads == 4);
    assert(!def_cfg.log_file.empty());
}

// проверка чтения конфигурационного файла и то, что флаги CLI перекрывают значения из файла
void test_08_config_file_and_cli_override() {
    ConfigLoader loader;
    const std::string cfg_path = "test_tmp.cfg";
    write_temp_file(cfg_path,
                    "# комментарий\n"
                    "   \n"
                    "width = 64\n"
                    "--height = 32\n"
                    "bg = 1,2,3\n"
                    "mode = 1\n"
                    "threads = 2\n"
                    "random = 10\n"
                    "seed = 77\n"
                    "out = cfg_out.ppm\n"
                    "pixel = 5,6\n");

    char a0[] = "compositor";
    char a1[] = "--config";
    char a2[] = "test_tmp.cfg";
    char a3[] = "--mode";
    char a4[] = "3";
    char a5[] = "--out";
    char a6[] = "cli_out.ppm";
    char* argv_cfg[] = {a0, a1, a2, a3, a4, a5, a6};

    ProgramConfig loaded = loader.load(7, argv_cfg);

    assert(loaded.width == 64);
    assert(loaded.height == 32);
    assert((loaded.bg_color == RgbColor{1, 2, 3}));
    assert(loaded.mode == 3);
    assert(loaded.threads == 2);
    assert(loaded.random_count == 10);
    assert(loaded.seed == 77u);
    assert(loaded.output_ppm == "cli_out.ppm");
    assert(loaded.query_x == 5 && loaded.query_y == 6);

    std::remove(cfg_path.c_str());
}

// проверка что компоненты RGB вне диапазона 0-255 отклоняются
void test_09_config_invalid_rgb_range() {
    ConfigLoader loader;
    char a0[] = "compositor";
    char k[] = "--bg";
    char v[] = "256,0,0";
    char* argv[] = {a0, k, v};
    expect_invalid_argument([&]() { (void)loader.load(3, argv); });
}

// проверка некорректный формат координат в --pixel (не "X,Y").
void test_10_config_invalid_pixel_format() {
    ConfigLoader loader;
    char a0[] = "compositor";
    char k[] = "--pixel";
    char v[] = "15";
    char* argv[] = {a0, k, v};
    expect_invalid_argument([&]() { (void)loader.load(3, argv); });
}

// проверка, что флаг без значения в конце командной строки приводит к ошибке
void test_11_config_missing_flag_value() {
    ConfigLoader loader;
    char a0[] = "compositor";
    char k[] = "--width";
    char* argv[] = {a0, k};
    expect_invalid_argument([&]() { (void)loader.load(2, argv); });
}

// проверка, что недопустимый номер режима отклоняется
void test_12_config_invalid_mode() {
    ConfigLoader loader;
    char a0[] = "compositor";
    char k[] = "--mode";
    char v[] = "4";
    char* argv[] = {a0, k, v};
    expect_invalid_argument([&]() { (void)loader.load(3, argv); });
}

// проверка детерминированность SeededRandomRectangleSource и краевой случай count = 0
void test_13_random_source_determinism_and_zero_count() {
    SeededRandomRectangleSource zero_src(0, 42, 100, 100);
    assert(zero_src.load_rectangles().empty());

    SeededRandomRectangleSource s1(15, 12345u, 200, 150);
    SeededRandomRectangleSource s2(15, 12345u, 200, 150);
    auto v1 = s1.load_rectangles();
    auto v2 = s2.load_rectangles();

    assert(v1.size() == 15 && v2.size() == 15);
    for (size_t i = 0; i < v1.size(); ++i) {
        assert(v1[i].index == static_cast<int>(i));
        assert(v1[i].x0 == v2[i].x0 && v1[i].y0 == v2[i].y0);
        assert(v1[i].width == v2[i].width && v1[i].height == v2[i].height);
        assert((v1[i].color == v2[i].color));
        assert(v1[i].priority == v2[i].priority);
    }
}

// проверка:
//  - ошибку при несуществующем файле
//  - корректное чтение валидного файла (с комментариями и пустыми строками)
//  - ошибку при width <= 0
//  - пустой файл / только комментарии даёт пустой список
void test_14_file_rectangle_source_valid_missing_and_invalid() {
    FileRectangleSource missing_src("definitely_missing_rects_file_12345.txt");
    expect_runtime_error([&]() { (void)missing_src.load_rectangles(); });

    // Валидный файл
    const std::string rects_path = "test_rects.txt";
    write_temp_file(rects_path,
                    "\n"
                    "  # заголовок\n"
                    "0 0 2 2 10 20 30 1\n"
                    "1 1 2 2 40 50 60 2\n");
    FileRectangleSource fsrc(rects_path);
    auto loaded_rects = fsrc.load_rectangles();
    assert(loaded_rects.size() == 2);
    assert(loaded_rects[0].index == 0 && loaded_rects[1].index == 1);
    assert(loaded_rects[0].width == 2 && loaded_rects[0].height == 2);
    assert((loaded_rects[0].color == RgbColor{10, 20, 30}));
    assert(loaded_rects[0].priority == 1);
    std::remove(rects_path.c_str());

    // width <= 0
    const std::string bad_rects_path = "test_bad_rects.txt";
    write_temp_file(bad_rects_path, "0 0 0 5 10 20 30 1\n");
    FileRectangleSource bad_fsrc(bad_rects_path);
    expect_runtime_error([&]() { (void)bad_fsrc.load_rectangles(); });
    std::remove(bad_rects_path.c_str());

    // Пустой файл / только комментарии
    const std::string empty_path = "test_empty_rects.txt";
    write_temp_file(empty_path, "# only comment\n\n   \n");
    FileRectangleSource empty_src(empty_path);
    assert(empty_src.load_rectangles().empty());
    std::remove(empty_path.c_str());
}


// проверка защиту от переполнения int при x0+width / y0+height и корректное отсечение фигур, частично или полностью вне холста.
// Также проверяем отрицательные координаты с частичным попаданием.
void test_15_draw_int_overflow_xy_and_outside_clipping() {
    Canvas c(8, 8, RgbColor{255, 255, 255});

    // Переполнение int при сложении x0 + width → фигура правее холста
    RectItem huge_x{0, std::numeric_limits<int>::max() - 2, 0, 10, 4,
                    RgbColor{1, 2, 3}, 1};
    long long touched_x = draw_rect_band(c, huge_x, 0, 8);
    assert(touched_x == 0);
    assert((c.color_at(7, 0) == RgbColor{255, 255, 255}));

    // Переполнение int при сложении y0 + height → фигура ниже холста
    RectItem huge_y{1, 0, std::numeric_limits<int>::max() - 1, 3, 10,
                    RgbColor{4, 5, 6}, 2};
    long long touched_y = draw_rect_band(c, huge_y, 0, 8);
    assert(touched_y == 0);
    assert((c.color_at(0, 7) == RgbColor{255, 255, 255}));

    // Частичное попадание справа (x0=5, width=10 → x в [5..7])
    RectItem partial_right{2, 5, 0, 10, 4, RgbColor{1, 2, 3}, 1};
    long long touched_partial = draw_rect_band(c, partial_right, 0, 8);
    assert(touched_partial == 12); // 3 столбца * 4 строки
    assert((c.color_at(5, 0) == RgbColor{1, 2, 3}));
    assert((c.color_at(4, 0) == RgbColor{255, 255, 255}));

    // Полностью вне холста
    RectItem outside_rect{3, 20, 20, 5, 5, RgbColor{9, 9, 9}, 10};
    assert(draw_rect_band(c, outside_rect, 0, 8) == 0);

    // Отрицательные координаты с частичным попаданием на холст
    // x0=-2, width=5 → видимая часть x=0..2 (3 пикселя)
    // y0=-1<0, height=3 → видимая часть y=0..1 (2 строки)
    Canvas c2(8, 8, RgbColor{0, 0, 0});
    RectItem neg_origin{4, -2, -1, 5, 3, RgbColor{50, 60, 70}, 3};
    long long touched_neg = draw_rect_band(c2, neg_origin, 0, 8);
    assert(touched_neg == 6); // 3 * 2
    assert((c2.color_at(0, 0) == RgbColor{50, 60, 70}));
    assert((c2.color_at(2, 1) == RgbColor{50, 60, 70}));
    assert((c2.color_at(3, 0) == RgbColor{0, 0, 0})); // уже за границей rect
}

// проверка что при threads > height активных потоков не больше высоты холста
void test_16_sync_renderer_threads_exceed_height() {
    Canvas c(4, 3, RgbColor{0, 0, 0});
    SeededRandomRectangleSource src(30, 999u, 4, 3);
    auto rects = src.load_rectangles();

    SynchronizedThreadRenderer sync_many(16);
    auto per_th = sync_many.render(c, rects);
    assert(per_th.size() == 3);
}

// проверка попиксельно1 эквивалентности mode 1 и mode 3 на наборе перекрывающихся прямоугольников
void test_17_mode_1_and_mode_3_pixel_equivalence() {
    Canvas c_m1(32, 24, RgbColor{12, 34, 56});
    Canvas c_m3(32, 24, RgbColor{12, 34, 56});
    SeededRandomRectangleSource overlap_src(80, 2026u, 32, 24);
    auto overlap_rects = overlap_src.load_rectangles();

    SingleThreadRenderer r1;
    SynchronizedThreadRenderer r3(4);
    (void)r1.render(c_m1, overlap_rects);
    (void)r3.render(c_m3, overlap_rects);

    assert(c_m1.covered_pixels_count() == c_m3.covered_pixels_count());

    for (int y = 0; y < c_m1.height(); ++y) {
        for (int x = 0; x < c_m1.width(); ++x) {
            assert((c_m1.color_at(x, y) == c_m3.color_at(x, y)));
            // Согласованность метаданных
            const PixelState& p1 = c_m1.pixel_at(x, y);
            const PixelState& p3 = c_m3.pixel_at(x, y);
            assert(p1.priority == p3.priority);
            assert(p1.rect_index == p3.rect_index);
        }
    }
}

// проверка что mode 2  не падает и возвращает корректное число потоков / покрытые пиксели
void test_18_mode_2_runs_without_crash() {
    Canvas c(16, 12, RgbColor{0, 0, 0});
    SeededRandomRectangleSource src(40, 777u, 16, 12);
    auto rects = src.load_rectangles();

    UnsynchronizedThreadRenderer r2(4);
    auto per_th = r2.render(c, rects);

    assert(per_th.size() == 4);
    assert(c.covered_pixels_count() > 0);
    // Просто убеждаемся, что можно безопасно читать пиксели
    (void)c.color_at(0, 0);
    (void)c.color_at(15, 11);
}

// проверка корректности заголовка P6 и размера бинарного тела, а также запись первого изменённого пикселя
void test_19_ppm_file_writer_header_and_size() {
    Canvas c(16, 10, RgbColor{100, 150, 200});
    c.try_apply_rect(0, 0, RectItem{0, 0, 0, 1, 1, RgbColor{7, 8, 9}, 1});

    const std::string ppm_path = "test_out.ppm";
    PpmFileWriter writer;
    writer.write_ppm(c, ppm_path);
    auto bytes = read_temp_bytes(ppm_path);

    std::string expected_header = "P6\n16 10\n255\n";
    assert(bytes.size() == expected_header.size() + static_cast<size_t>(16 * 10 * 3));
    for (size_t i = 0; i < expected_header.size(); ++i) {
        assert(bytes[i] == expected_header[i]);
    }

    size_t offset = expected_header.size();
    assert(static_cast<uint8_t>(bytes[offset]) == 7);
    assert(static_cast<uint8_t>(bytes[offset + 1]) == 8);
    assert(static_cast<uint8_t>(bytes[offset + 2]) == 9);

    std::remove(ppm_path.c_str());
}

// Проверяем буферизацию, запись в файл и очистку буфера при flush()
void test_20_buffered_logger_flush_and_clear() {
    const std::string log_path = "test_app.log";
    std::remove(log_path.c_str());

    BufferedLogger logger(log_path);
    logger.log("line_one");
    logger.log("line_two");
    logger.flush();
    logger.flush(); // повторный flush — буфер уже пуст

    std::string content = read_temp_text(log_path);
    assert(content == "line_one\nline_two\n");
    std::remove(log_path.c_str());
}


int main() {
    test_01_canvas_invalid_dimensions();
    test_02_canvas_coordinate_bounds_and_background();
    test_03_canvas_lower_priority_does_not_overwrite();
    test_04_canvas_equal_priority_higher_index_wins();
    test_05_canvas_equal_priority_lower_index_loses();
    test_06_canvas_negative_priority_over_background();

    test_07_config_default_empty_args();
    test_08_config_file_and_cli_override();
    test_09_config_invalid_rgb_range();
    test_10_config_invalid_pixel_format();
    test_11_config_missing_flag_value();
    test_12_config_invalid_mode();

    test_13_random_source_determinism_and_zero_count();
    test_14_file_rectangle_source_valid_missing_and_invalid();

    test_15_draw_int_overflow_xy_and_outside_clipping();
    test_16_sync_renderer_threads_exceed_height();
    test_17_mode_1_and_mode_3_pixel_equivalence();
    test_18_mode_2_runs_without_crash();

    test_19_ppm_file_writer_header_and_size();
    test_20_buffered_logger_flush_and_clear();

    std::cout << "20 тестов успешно пройдены!\n";
    return 0;
}