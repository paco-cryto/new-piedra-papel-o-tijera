#include "game.hpp"

#include "rps_core.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <unistd.h>

namespace rps {

namespace {

std::string trim_copy(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string to_lower_copy(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

bool parse_int_strict(const std::string& text, int& out) {
    const std::string trimmed = trim_copy(text);
    if (trimmed.empty()) {
        return false;
    }
    try {
        std::size_t pos = 0;
        int val = std::stoi(trimmed, &pos);
        if (pos != trimmed.size()) {
            return false;
        }
        out = val;
        return true;
    } catch (...) {
        return false;
    }
}

std::array<std::string, 5> move_art_lines(RpsMove move) {
    switch (move) {
        case RPS_ROCK:
            return {{
                "    _______    ",
                "---'   ____)   ",
                "      (_____)  ",
                "      (_____)  ",
                "---.__(___)    ",
            }};
        case RPS_PAPER:
            return {{
                "    _______    ",
                "---'   ____)__ ",
                "          ____)",
                "          ____)",
                "---._________) ",
            }};
        case RPS_SCISSORS:
            return {{
                "    _______    ",
                "---'   ____)__ ",
                "          ____)",
                "       _______)",
                "---.__(___)    ",
            }};
        default:
            return {{
                "               ",
                "               ",
                "       ?       ",
                "               ",
                "               ",
            }};
    }
}

const char* kReset = "\033[0m";
const char* kBold = "\033[1m";
const char* kCyan = "\033[36m";
const char* kGreen = "\033[32m";
const char* kRed = "\033[31m";
const char* kYellow = "\033[33m";
const char* kMagenta = "\033[35m";
const char* kDim = "\033[2m";

}  // namespace

Game::Game(GameConfig config)
    : config_(std::move(config)),
      save_(default_save()),
      show_ai_telemetry_(config_.debug_mode) {
    const char* no_color = std::getenv("NO_COLOR");
    use_color_ = (isatty(STDOUT_FILENO) != 0) && (no_color == nullptr || no_color[0] == '\0');

    if (load_save(config_.save_path, save_)) {
        ai_.import_history(save_.player_move_counts,
                           save_.player_markov1,
                           save_.recent_player_moves);
    }
}

std::string Game::color(const char* ansi_code) const {
    return use_color_ ? std::string(ansi_code) : std::string();
}

std::string Game::reset_color() const {
    return use_color_ ? std::string(kReset) : std::string();
}

bool Game::read_line(std::string& out) const {
    if (!std::getline(std::cin, out)) {
        return false;
    }
    return true;
}

void Game::persist_state() {
    save_.player_move_counts = ai_.move_counts();
    save_.player_markov1 = ai_.markov1();
    save_.recent_player_moves = ai_.export_recent_moves(32);
    write_save(config_.save_path, save_);
}

void Game::print_banner() const {
    std::cout << '\n'
              << color(kCyan) << color(kBold)
              << "========================================================\n"
              << "        PIEDRA, PAPEL O TIJERA  (255 + 1 NIVELES)\n"
              << "========================================================\n"
              << reset_color();

    std::cout << " Progreso: " << color(kBold) << save_.highest_level_cleared
              << "/" << RPS_TOTAL_LEVELS << reset_color() << " niveles superados";
    if (save_.campaign_completed) {
        std::cout << "  " << color(kGreen) << "[COMPLETADO]" << reset_color();
    }
    if (save_.secret_beaten) {
        std::cout << "  " << color(kMagenta) << "[OMEGA-256 VENCIDO]" << reset_color();
    }
    std::cout << '\n';

    if (config_.debug_mode) {
        std::cout << color(kYellow) << color(kBold)
                  << " [MODO DEBUG ACTIVO] Nivel 256 accesible | Telemetria IA: "
                  << (show_ai_telemetry_ ? "ON" : "OFF")
                  << reset_color() << '\n';
    }
}

void Game::print_menu() const {
    std::cout << "\n-------------------- MENU PRINCIPAL --------------------\n";
    if (save_.campaign_completed) {
        std::cout << "  1) Jugar nivel " << save_.current_level << " / " << RPS_TOTAL_LEVELS
                  << " (" << rps_tier_name_es(save_.current_level) << ")\n";
    } else {
        std::cout << "  1) Continuar campana (Nivel " << save_.current_level
                  << " / " << RPS_TOTAL_LEVELS << " - "
                  << rps_tier_name_es(save_.current_level) << ")\n";
    }

    const int max_lvl = max_selectable_level(save_, config_.debug_mode);
    std::cout << "  2) Seleccionar nivel (1.." << std::min(max_lvl, RPS_TOTAL_LEVELS) << ")\n";

    if (save_.secret_unlocked || config_.debug_mode) {
        std::cout << color(kMagenta) << color(kBold)
                  << "  3) NIVEL SECRETO 256: OMEGA-256 (Dificultad Maxima)"
                  << reset_color() << '\n';
    }

    std::cout << "  4) Estadisticas\n";
    std::cout << "  5) Reiniciar progreso\n";

    if (config_.debug_mode) {
        std::cout << color(kYellow)
                  << "  D) Herramientas Debug\n"
                  << reset_color();
    }

    std::cout << "  0) Salir\n";
    std::cout << "--------------------------------------------------------\n";
    std::cout << "Elige una opcion: ";
}

void Game::print_move_art(RpsMove player, RpsMove machine) const {
    const auto p_art = move_art_lines(player);
    const auto m_art = move_art_lines(machine);

    std::cout << '\n'
              << "  " << color(kCyan) << "TU: " << std::left << std::setw(15)
              << rps_move_name_es(player) << reset_color()
              << "  VS  "
              << color(kRed) << "MAQUINA: " << rps_move_name_es(machine)
              << reset_color() << '\n';

    for (std::size_t i = 0; i < p_art.size(); ++i) {
        std::cout << "  " << p_art[i] << "        " << m_art[i] << '\n';
    }
    std::cout << std::right;
}

void Game::print_stats() const {
    const int decisive = save_.wins + save_.losses;
    const double win_rate =
        (decisive > 0) ? (100.0 * static_cast<double>(save_.wins) / static_cast<double>(decisive))
                       : 0.0;

    std::cout << "\n--------------------- ESTADISTICAS ---------------------\n";
    std::cout << " Nivel actual:            " << save_.current_level << " / " << RPS_TOTAL_LEVELS << '\n';
    std::cout << " Maximo nivel superado:   " << save_.highest_level_cleared << " / " << RPS_TOTAL_LEVELS << '\n';
    std::cout << " Campana completada:      " << (save_.campaign_completed ? "Si" : "No") << '\n';
    std::cout << " Nivel secreto 256:       "
              << (save_.secret_beaten ? "VENCIDO"
                  : (save_.secret_unlocked ? "Desbloqueado"
                     : (config_.debug_mode ? "Bloqueado (visible via --debug)" : "Bloqueado")))
              << '\n';
    std::cout << " Rondas totales:          " << save_.total_rounds << '\n';
    std::cout << " Victorias / Derrotas:    " << save_.wins << " / " << save_.losses << '\n';
    std::cout << " Empates:                 " << save_.draws << '\n';
    std::cout << " % de victoria (sin emp): " << std::fixed << std::setprecision(1)
              << win_rate << "%\n";
    std::cout << " Racha actual / mejor:    " << save_.current_streak << " / "
              << save_.best_streak << '\n';
    std::cout << " Jugadas registradas:     "
              << "Piedra=" << ai_.move_counts()[RPS_ROCK]
              << " | Papel=" << ai_.move_counts()[RPS_PAPER]
              << " | Tijera=" << ai_.move_counts()[RPS_SCISSORS] << '\n';
    std::cout << "--------------------------------------------------------\n";
}

bool Game::play_single_level(int level, bool& returned_to_menu) {
    returned_to_menu = false;
    const bool is_secret = (rps_is_secret_level(level) != 0);

    std::cout << '\n';
    if (is_secret) {
        std::cout << color(kMagenta) << color(kBold)
                  << "=== NIVEL SECRETO 256 :: OMEGA-256 (DIFICULTAD MAXIMA) ==="
                  << reset_color() << '\n';
        std::cout << "Una ronda decisiva contra la IA maxima. ¡Suerte!\n";
    } else {
        std::cout << color(kCyan) << color(kBold)
                  << "=== NIVEL " << level << " / " << RPS_TOTAL_LEVELS
                  << " :: " << rps_tier_name_es(level) << " ==="
                  << reset_color() << '\n';
        std::cout << "Gana 1 ronda para superar el nivel.\n";
    }

    int round_in_level = 1;
    while (true) {
        // The machine commits its prediction strictly before reading the player's move.
        const AiDecision decision = ai_.decide(level);

        std::cout << "\n[Nivel " << level << " | Ronda " << round_in_level << "] "
                  << "Elige: (1) Piedra  (2) Papel  (3) Tijera  (0) Menu: ";

        std::string input;
        if (!read_line(input)) {
            returned_to_menu = true;
            return false;
        }

        const std::string lower = to_lower_copy(trim_copy(input));
        if (lower == "0" || lower == "q" || lower == "salir" || lower == "menu") {
            returned_to_menu = true;
            return false;
        }

        const RpsMove player_move = rps_parse_move(lower.c_str());
        if (!rps_is_valid_move(player_move)) {
            std::cout << color(kYellow)
                      << "Entrada invalida. Usa 1 (piedra), 2 (papel), 3 (tijera) o 0 (menu)."
                      << reset_color() << '\n';
            continue;
        }

        const RpsMatchResult result = rps_play_round(player_move, decision.move);
        print_move_art(result.player_move, result.machine_move);

        if (config_.debug_mode && show_ai_telemetry_) {
            std::cout << color(kDim)
                      << " [DEBUG IA] Estrategia: " << decision.strategy
                      << " | Prediccion: " << rps_move_name_es(decision.predicted_player)
                      << " | Confianza: " << decision.confidence_pct << "%"
                      << " | Prob. counter: " << decision.counter_chance_pct << "%"
                      << reset_color() << '\n';
        }

        ai_.observe(result.player_move, result.machine_move, result.outcome);
        save_.total_rounds += 1;

        if (result.outcome == RPS_DRAW) {
            save_.draws += 1;
            persist_state();
            std::cout << color(kYellow) << color(kBold)
                      << " -> " << rps_outcome_name_es(result.outcome)
                      << "! Se repite la ronda." << reset_color() << '\n';
            round_in_level += 1;
            continue;
        }

        if (result.outcome == RPS_WIN) {
            save_.wins += 1;
            save_.current_streak += 1;
            save_.best_streak = std::max(save_.best_streak, save_.current_streak);

            if (is_secret) {
                save_.secret_beaten = true;
                save_.secret_unlocked = true;
                persist_state();
                std::cout << color(kGreen) << color(kBold)
                          << "\n -> ¡" << rps_outcome_name_es(result.outcome)
                          << "! HAS DERROTADO A OMEGA-256 (NIVEL MAXIMO)."
                          << reset_color() << '\n';
                return true;
            }

            if (level > save_.highest_level_cleared) {
                save_.highest_level_cleared = level;
            }

            bool just_completed_campaign = false;
            if (level >= RPS_TOTAL_LEVELS) {
                if (!save_.campaign_completed) {
                    just_completed_campaign = true;
                }
                save_.campaign_completed = true;
                save_.secret_unlocked = true;
                save_.current_level = RPS_TOTAL_LEVELS;
            } else if (level >= save_.current_level) {
                save_.current_level = level + 1;
            }

            persist_state();
            std::cout << color(kGreen) << color(kBold)
                      << " -> " << rps_outcome_name_es(result.outcome)
                      << "! Nivel " << level << " superado."
                      << reset_color() << '\n';

            if (just_completed_campaign) {
                std::cout << color(kMagenta) << color(kBold)
                          << "\n*** ¡FELICIDADES! Has completado los 255 niveles principales. ***\n"
                          << "*** Se ha desbloqueado el Nivel Secreto 256: OMEGA-256! ***\n"
                          << reset_color();
            }
            return true;
        }

        // RPS_LOSE
        save_.losses += 1;
        save_.current_streak = 0;
        persist_state();
        std::cout << color(kRed) << color(kBold)
                  << " -> " << rps_outcome_name_es(result.outcome)
                  << ". La maquina defendio el nivel " << level << "."
                  << reset_color() << '\n';
        return false;
    }
}

void Game::play_campaign_from(int start_level) {
    int level = std::clamp(start_level, 1, RPS_SECRET_LEVEL);

    while (true) {
        bool returned_to_menu = false;
        const bool won = play_single_level(level, returned_to_menu);
        if (returned_to_menu) {
            return;
        }

        if (won) {
            if (rps_is_secret_level(level)) {
                std::cout << "¿Volver a desafiar a OMEGA-256? (s/N): ";
                std::string ans;
                if (!read_line(ans)) return;
                const std::string lower = to_lower_copy(trim_copy(ans));
                if (lower != "s" && lower != "si" && lower != "y") {
                    return;
                }
                continue;
            }

            if (level < RPS_TOTAL_LEVELS) {
                std::cout << "¿Avanzar al nivel " << (level + 1) << "? (S/n): ";
                std::string ans;
                if (!read_line(ans)) return;
                const std::string lower = to_lower_copy(trim_copy(ans));
                if (lower == "n" || lower == "no" || lower == "0" || lower == "q") {
                    return;
                }
                level += 1;
                continue;
            }

            // Player just beat level 255
            if (save_.secret_unlocked || config_.debug_mode) {
                std::cout << "¿Desafiar ahora al Nivel Secreto 256 (OMEGA-256)? (S/n): ";
                std::string ans;
                if (!read_line(ans)) return;
                const std::string lower = to_lower_copy(trim_copy(ans));
                if (lower == "n" || lower == "no" || lower == "0" || lower == "q") {
                    return;
                }
                level = RPS_SECRET_LEVEL;
                continue;
            }
            return;
        }

        // Player lost this level
        std::cout << "¿Reintentar el nivel " << level << "? (S/n): ";
        std::string ans;
        if (!read_line(ans)) return;
        const std::string lower = to_lower_copy(trim_copy(ans));
        if (lower == "n" || lower == "no" || lower == "0" || lower == "q") {
            return;
        }
    }
}

void Game::menu_select_level() {
    const int max_lvl = max_selectable_level(save_, config_.debug_mode);
    const int max_normal = std::min(max_lvl, RPS_TOTAL_LEVELS);
    std::cout << "\nIngresa el nivel a jugar (1.." << max_normal;
    if (save_.secret_unlocked || config_.debug_mode) {
        std::cout << ", o 256 para OMEGA-256";
    }
    std::cout << ", 0 para cancelar): ";

    std::string input;
    if (!read_line(input)) return;

    int chosen = 0;
    if (!parse_int_strict(input, chosen)) {
        std::cout << "Nivel invalido.\n";
        return;
    }
    if (chosen == 0) {
        return;
    }
    if (chosen == RPS_SECRET_LEVEL && !(save_.secret_unlocked || config_.debug_mode)) {
        std::cout << color(kRed)
                  << "El nivel 256 solo se desbloquea completando los 255 niveles."
                  << reset_color() << '\n';
        return;
    }
    if (chosen < 1 || chosen > max_lvl) {
        std::cout << "Nivel fuera de rango o aun bloqueado.\n";
        return;
    }

    play_campaign_from(chosen);
}

void Game::menu_reset_progress() {
    std::cout << "\n¿Seguro que deseas reiniciar todo el progreso y estadisticas? (s/N): ";
    std::string ans;
    if (!read_line(ans)) return;
    const std::string lower = to_lower_copy(trim_copy(ans));
    if (lower != "s" && lower != "si" && lower != "y") {
        std::cout << "Reinicio cancelado.\n";
        return;
    }

    save_ = default_save();
    ai_.reset_history();
    persist_state();
    std::cout << color(kGreen) << "Progreso reiniciado." << reset_color() << '\n';
}

void Game::debug_show_ai_memory() const {
    std::cout << "\n[DEBUG] Memoria de la IA:\n";
    std::cout << " Observaciones totales: " << ai_.total_observed() << '\n';
    const auto& counts = ai_.move_counts();
    std::cout << " Frecuencias: Piedra=" << counts[RPS_ROCK]
              << ", Papel=" << counts[RPS_PAPER]
              << ", Tijera=" << counts[RPS_SCISSORS] << '\n';
    const auto& m1 = ai_.markov1();
    std::cout << " Matriz Markov-1 (fila=anterior, col=siguiente [R, P, T]):\n";
    for (int i = 0; i < RPS_MOVE_COUNT; ++i) {
        std::cout << "   despues de " << std::left << std::setw(7)
                  << rps_move_name_es(static_cast<RpsMove>(i))
                  << ": [" << m1[i][0] << ", " << m1[i][1] << ", " << m1[i][2] << "]\n";
    }
    std::cout << std::right;
}

void Game::debug_run_simulation() {
    std::cout << "\n[DEBUG] Simular nivel (1..256): ";
    std::string level_in;
    if (!read_line(level_in)) return;
    int level = 0;
    if (!parse_int_strict(level_in, level) || !rps_is_valid_level(level)) {
        std::cout << "Nivel invalido.\n";
        return;
    }

    std::cout << "Patron simulado: (1) Siempre Piedra  (2) Ciclo R->P->T  (3) Aleatorio: ";
    std::string pat_in;
    if (!read_line(pat_in)) return;
    int pat = 0;
    if (!parse_int_strict(pat_in, pat) || pat < 1 || pat > 3) {
        std::cout << "Patron invalido.\n";
        return;
    }

    MachineAI sim_ai(42u);
    unsigned int player_rng = 1337u;
    int p_wins = 0, m_wins = 0, draws = 0;
    constexpr int kRounds = 500;

    for (int i = 0; i < kRounds; ++i) {
        AiDecision d = sim_ai.decide(level);
        RpsMove pm = RPS_ROCK;
        if (pat == 2) {
            pm = static_cast<RpsMove>(i % 3);
        } else if (pat == 3) {
            pm = static_cast<RpsMove>(rps_xorshift32(&player_rng) % 3u);
        }
        RpsOutcome out = rps_evaluate(pm, d.move);
        sim_ai.observe(pm, d.move, out);
        if (out == RPS_WIN) ++p_wins;
        else if (out == RPS_LOSE) ++m_wins;
        else ++draws;
    }

    std::cout << "[DEBUG] Nivel " << level << " (" << rps_tier_name_es(level)
              << ") en " << kRounds << " rondas:\n"
              << "  Jugador gana: " << p_wins << " (" << (100.0 * p_wins / kRounds) << "%)\n"
              << "  Maquina gana: " << m_wins << " (" << (100.0 * m_wins / kRounds) << "%)\n"
              << "  Empates:      " << draws << " (" << (100.0 * draws / kRounds) << "%)\n";
}

void Game::menu_debug_tools() {
    while (true) {
        std::cout << color(kYellow) << "\n------------------ HERRAMIENTAS DEBUG ------------------\n"
                  << reset_color();
        std::cout << "  1) Saltar directamente a un nivel (1..256)\n";
        std::cout << "  2) Activar/desactivar telemetria IA (actual: "
                  << (show_ai_telemetry_ ? "ON" : "OFF") << ")\n";
        std::cout << "  3) Desbloquear campana completa (255/255 + Nivel 256)\n";
        std::cout << "  4) Ver memoria interna de la IA\n";
        std::cout << "  5) Ejecutar simulacion de balance IA (500 rondas)\n";
        std::cout << "  6) Reiniciar progreso\n";
        std::cout << "  0) Volver al menu principal\n";
        std::cout << "Opcion debug: ";

        std::string input;
        if (!read_line(input)) return;
        const std::string cmd = to_lower_copy(trim_copy(input));

        if (cmd == "0") {
            return;
        } else if (cmd == "1") {
            std::cout << "Nivel destino (1..256): ";
            std::string lvl_in;
            if (!read_line(lvl_in)) return;
            int lvl = 0;
            if (parse_int_strict(lvl_in, lvl) && rps_is_valid_level(lvl)) {
                play_campaign_from(lvl);
            } else {
                std::cout << "Nivel invalido.\n";
            }
        } else if (cmd == "2") {
            show_ai_telemetry_ = !show_ai_telemetry_;
            std::cout << "Telemetria IA: " << (show_ai_telemetry_ ? "ON" : "OFF") << '\n';
        } else if (cmd == "3") {
            save_.highest_level_cleared = RPS_TOTAL_LEVELS;
            save_.current_level = RPS_TOTAL_LEVELS;
            save_.campaign_completed = true;
            save_.secret_unlocked = true;
            persist_state();
            std::cout << color(kGreen)
                      << "Campana marcada como completada. Nivel 256 desbloqueado."
                      << reset_color() << '\n';
        } else if (cmd == "4") {
            debug_show_ai_memory();
        } else if (cmd == "5") {
            debug_run_simulation();
        } else if (cmd == "6") {
            menu_reset_progress();
        } else {
            std::cout << "Opcion debug invalida.\n";
        }
    }
}

int Game::run() {
    print_banner();

    while (true) {
        print_menu();
        std::string input;
        if (!read_line(input)) {
            std::cout << "\nHasta pronto.\n";
            break;
        }

        const std::string cmd = to_lower_copy(trim_copy(input));
        if (cmd == "0" || cmd == "q" || cmd == "salir") {
            persist_state();
            std::cout << "\n¡Gracias por jugar! Progreso guardado en " << config_.save_path << ".\n";
            break;
        } else if (cmd == "1") {
            play_campaign_from(save_.current_level);
        } else if (cmd == "2") {
            menu_select_level();
        } else if (cmd == "3") {
            if (save_.secret_unlocked || config_.debug_mode) {
                play_campaign_from(RPS_SECRET_LEVEL);
            } else {
                std::cout << "Opcion no disponible.\n";
            }
        } else if (cmd == "4") {
            print_stats();
        } else if (cmd == "5") {
            menu_reset_progress();
        } else if (cmd == "d" && config_.debug_mode) {
            menu_debug_tools();
        } else {
            std::cout << "Opcion invalida. Intenta de nuevo.\n";
        }
    }

    return 0;
}

}  // namespace rps
