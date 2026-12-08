#include <iostream>
#include <memory>
#include "App.h"
#include "Data.h"
#include "Drawing.h"
#include "Input.h"

int main(int argc, char* argv[]) {
    try {
        ConfigLoader loader;
        ProgramConfig cfg = loader.load(argc, argv);

        std::unique_ptr<IRectangleSource> source;
        if (!cfg.rects_file.empty()) {
            source = std::make_unique<FileRectangleSource>(cfg.rects_file);
        } else {
            source = std::make_unique<SeededRandomRectangleSource>(
                cfg.random_count, cfg.seed, cfg.width, cfg.height);
        }

        std::unique_ptr<IRenderer> renderer;
        if (cfg.mode == 1) {
            renderer = std::make_unique<SingleThreadRenderer>();
        } else if (cfg.mode == 2) {
            renderer = std::make_unique<UnsynchronizedThreadRenderer>(cfg.threads);
        } else {
            renderer = std::make_unique<SynchronizedThreadRenderer>(cfg.threads);
        }

        PpmFileWriter writer;
        BufferedLogger logger(cfg.log_file);

        CompositorApp app(*source, *renderer, writer, logger);
        app.run(cfg);
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка"<< ex.what() ;
        return 1;
    }
}



// // ./compositor --mode 1 --width 2000 --height 2000  --bg 255,255,255 --random 50000 --seed 42 --threads 100 --out m1.ppm --pixel 4,4
// ./compositor --mode 2 --width 2000 --height 2000  --bg 255,255,255 --random 200 --seed 42 --threads 8 --out m1.ppm --pixel 4,4
// ./compositor --mode 3 --width 2000 --height 2000  --bg 255,255,255 --random 200 --seed 42 --threads 8 --out m3.ppm --pixel 4,4


// ./compositor --mode 1 --width 2000 --height 2000 --rects con.txt --out m1.ppm
// ./compositor --mode 2 --width 2000 --height 2000 --rects con.txt --out m1.ppm --threads 8
// ./compositor --mode 3 --width 2000 --height 2000 --rects con.txt --out m3.ppm --threads 8



