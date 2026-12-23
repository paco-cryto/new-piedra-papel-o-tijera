#include "ai.hpp"
#include "rps_core.h"
#include "save.hpp"

#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>

namespace {

void test_c_core_rules() {
    assert(RPS_TOTAL_LEVELS == 255);
    assert(RPS_SECRET_LEVEL == 256);

    assert(rps_is_valid_level(1));
    assert(rps_is_valid_level(255));
    assert(rps_is_valid_level(256));
    assert(!rps_is_valid_level(0));
    assert(!rps_is_valid_level(257));
    assert(!rps_is_secret_level(255));
    assert(rps_is_secret_level(256));

    // Draws
    assert(rps_evaluate(RPS_ROCK, RPS_ROCK) == RPS_DRAW);
    assert(rps_evaluate(RPS_PAPER, RPS_PAPER) == RPS_DRAW);
    assert(rps_evaluate(RPS_SCISSORS, RPS_SCISSORS) == RPS_DRAW);

    // Wins
    assert(rps_evaluate(RPS_ROCK, RPS_SCISSORS) == RPS_WIN);
    assert(rps_evaluate(RPS_PAPER, RPS_ROCK) == RPS_WIN);
    assert(rps_evaluate(RPS_SCISSORS, RPS_PAPER) == RPS_WIN);

    // Losses
    assert(rps_evaluate(RPS_ROCK, RPS_PAPER) == RPS_LOSE);
    assert(rps_evaluate(RPS_PAPER, RPS_SCISSORS) == RPS_LOSE);
    assert(rps_evaluate(RPS_SCISSORS, RPS_ROCK) == RPS_LOSE);

    // Counter / losing moves
    assert(rps_counter_move(RPS_ROCK) == RPS_PAPER);
    assert(rps_counter_move(RPS_PAPER) == RPS_SCISSORS);
    assert(rps_counter_move(RPS_SCISSORS) == RPS_ROCK);

    assert(rps_losing_move(RPS_ROCK) == RPS_SCISSORS);
    assert(rps_losing_move(RPS_PAPER) == RPS_ROCK);
    assert(rps_losing_move(RPS_SCISSORS) == RPS_PAPER);

    // Parser
    assert(rps_parse_move("1") == RPS_ROCK);
    assert(rps_parse_move("  Piedra  ") == RPS_ROCK);
    assert(rps_parse_move("R") == RPS_ROCK);
    assert(rps_parse_move("2") == RPS_PAPER);
    assert(rps_parse_move("papel") == RPS_PAPER);
    assert(rps_parse_move("p") == RPS_PAPER);
    assert(rps_parse_move("3") == RPS_SCISSORS);
    assert(rps_parse_move("TIJERAS") == RPS_SCISSORS);
    assert(rps_parse_move("t") == RPS_SCISSORS);
    assert(rps_parse_move("invalid") == RPS_MOVE_INVALID);
    assert(rps_parse_move("") == RPS_MOVE_INVALID);
    assert(rps_parse_move(nullptr) == RPS_MOVE_INVALID);

    std::cout << "[OK] test_c_core_rules\n";
}

double simulate_machine_win_rate(int level, int pattern_mode, int rounds) {
    rps::MachineAI ai(12345u);
    unsigned int player_rng = 98765u;
    int machine_wins = 0;

    for (int i = 0; i < rounds; ++i) {
        rps::AiDecision d = ai.decide(level);
        assert(rps_is_valid_move(d.move));

        RpsMove pm = RPS_ROCK;
        if (pattern_mode == 1) {
            // Repeating cycle R -> P -> S
            pm = static_cast<RpsMove>(i % 3);
        } else if (pattern_mode == 2) {
            // Pure random player
            pm = static_cast<RpsMove>(rps_xorshift32(&player_rng) % 3u);
        }

        RpsOutcome out = rps_evaluate(pm, d.move);
        if (out == RPS_LOSE) {
            ++machine_wins;
        }
        ai.observe(pm, d.move, out);
    }

    return static_cast<double>(machine_wins) / static_cast<double>(rounds);
}

void test_ai_progression_and_fairness() {
    // Against constant Piedra player, higher levels must decisively outperform lower levels.
    const double wr_lvl1 = simulate_machine_win_rate(1, 0, 600);
    const double wr_lvl120 = simulate_machine_win_rate(120, 0, 600);
    const double wr_lvl255 = simulate_machine_win_rate(255, 0, 600);
    const double wr_lvl256 = simulate_machine_win_rate(256, 0, 600);

    std::cout << "  Constante Piedra -> L1: " << wr_lvl1
              << ", L120: " << wr_lvl120
              << ", L255: " << wr_lvl255
              << ", L256: " << wr_lvl256 << '\n';

    assert(wr_lvl1 < 0.45);
    assert(wr_lvl120 > wr_lvl1 + 0.15);
    assert(wr_lvl255 > 0.80);
    assert(wr_lvl256 >= 0.90);

    // Against repeating cycle R->P->S, level 256 must crush the pattern.
    const double cyc_lvl1 = simulate_machine_win_rate(1, 1, 600);
    const double cyc_lvl256 = simulate_machine_win_rate(256, 1, 600);
    std::cout << "  Ciclo R->P->S    -> L1: " << cyc_lvl1
              << ", L256: " << cyc_lvl256 << '\n';
    assert(cyc_lvl256 > 0.85);
    assert(cyc_lvl256 > cyc_lvl1 + 0.40);

    // Against pure random player, even level 256 must be ~33% (no cheating/peeking).
    const double rand_lvl256 = simulate_machine_win_rate(256, 2, 1200);
    std::cout << "  Aleatorio        -> L256: " << rand_lvl256 << '\n';
    assert(rand_lvl256 > 0.27 && rand_lvl256 < 0.40);

    std::cout << "[OK] test_ai_progression_and_fairness\n";
}

void test_save_and_gating() {
    const std::string tmp_path = "build/test_savegame.tmp";
    std::remove(tmp_path.c_str());

    rps::SaveData s = rps::default_save();
    assert(rps::max_selectable_level(s, false) == 1);
    assert(rps::max_selectable_level(s, true) == RPS_SECRET_LEVEL);

    s.current_level = 42;
    s.highest_level_cleared = 41;
    s.wins = 41;
    s.losses = 10;
    s.draws = 7;
    s.total_rounds = 58;
    s.current_streak = 5;
    s.best_streak = 12;
    s.player_move_counts = {{20, 18, 20}};
    s.player_markov1[0] = {{5, 10, 4}};
    s.recent_player_moves = {0, 1, 2, 0, 1};

    assert(rps::write_save(tmp_path, s));

    rps::SaveData loaded;
    assert(rps::load_save(tmp_path, loaded));
    assert(loaded.current_level == 42);
    assert(loaded.highest_level_cleared == 41);
    assert(!loaded.secret_unlocked);
    assert(rps::max_selectable_level(loaded, false) == 42);
    assert(loaded.wins == 41);
    assert(loaded.losses == 10);
    assert(loaded.draws == 7);
    assert(loaded.best_streak == 12);
    assert(loaded.player_move_counts[1] == 18);
    assert(loaded.player_markov1[0][1] == 10);
    assert(loaded.recent_player_moves.size() == 5);

    // Completing level 255 unlocks secret level 256 without debug mode.
    loaded.highest_level_cleared = 255;
    assert(rps::write_save(tmp_path, loaded));
    rps::SaveData completed;
    assert(rps::load_save(tmp_path, completed));
    assert(completed.campaign_completed);
    assert(completed.secret_unlocked);
    assert(rps::max_selectable_level(completed, false) == RPS_SECRET_LEVEL);

    // Verify AI can import persisted history and retain counts.
    rps::MachineAI ai(7u);
    ai.import_history(completed.player_move_counts,
                      completed.player_markov1,
                      completed.recent_player_moves);
    assert(ai.total_observed() == 58);

    std::remove(tmp_path.c_str());
    std::cout << "[OK] test_save_and_gating\n";
}

}  // namespace

int main() {
    test_c_core_rules();
    test_ai_progression_and_fairness();
    test_save_and_gating();
    std::cout << "\nTodas las pruebas pasaron correctamente.\n";
    return 0;
}
