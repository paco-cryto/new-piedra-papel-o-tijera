#include "game.hpp"

#include <iostream>
#include <string>

namespace {

void print_help(const char* prog) {
    std::cout << "Uso: " << prog << " [opciones]\n\n"
              << "Opciones:\n"
              << "  --debug             Activa el modo debug (acceso directo al nivel 256 y herramientas)\n"
              << "  --save <archivo>    Usa un archivo de guardado distinto (por defecto: savegame.dat)\n"
              << "  --help, -h          Muestra esta ayuda\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    rps::GameConfig config;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--debug") {
            config.debug_mode = true;
        } else if (arg == "--help" || arg == "-h") {
            print_help(argv[0]);
            return 0;
        } else if (arg == "--save" && i + 1 < argc) {
            config.save_path = argv[++i];
        } else {
            std::cerr << "Argumento desconocido: " << arg << "\n";
            print_help(argv[0]);
            return 1;
        }
    }

    rps::Game game(config);
    return game.run();
}
