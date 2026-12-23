#include "ai.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <random>

namespace rps {

namespace {

int clamp_int(int value, int lo, int hi) {
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

int argmax3(const std::array<double, 3>& scores, int fallback_index) {
    int best = fallback_index;
    double best_val = scores[best];
    for (int i = 0; i < RPS_MOVE_COUNT; ++i) {
        if (scores[i] > best_val + 1e-9) {
            best = i;
            best_val = scores[i];
        }
    }
    return best;
}

double sum3(const std::array<double, 3>& scores) {
    return scores[0] + scores[1] + scores[2];
}

int normalize_confidence(const std::array<double, 3>& scores) {
    const double total = sum3(scores);
    if (total <= 1e-9) {
        return 0;
    }
    const double best = *std::max_element(scores.begin(), scores.end());
    return clamp_int(static_cast<int>(std::lround((best / total) * 100.0)), 0, 100);
}

unsigned int make_default_seed() {
    std::random_device rd;
    unsigned int s = rd();
    auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    s ^= static_cast<unsigned int>(now & 0xFFFFFFFFu);
    s ^= static_cast<unsigned int>((now >> 32) & 0xFFFFFFFFu);
    if (s == 0u) {
        s = 0xA5A55A5Au;
    }
    return s;
}

}  // namespace

MachineAI::MachineAI(unsigned int seed) {
    reseed(seed);
    reset_history();
}

void MachineAI::reseed(unsigned int seed) {
    rng_state_ = (seed == 0u) ? make_default_seed() : seed;
}

void MachineAI::reset_history() {
    move_counts_ = {{0, 0, 0}};
    for (auto& row : markov1_) {
        row = {{0, 0, 0}};
    }
    for (auto& plane : markov2_) {
        for (auto& row : plane) {
            row = {{0, 0, 0}};
        }
    }
    recent_moves_.clear();
    last_player_move_ = RPS_MOVE_INVALID;
    last_machine_move_ = RPS_MOVE_INVALID;
    last_outcome_ = RPS_DRAW;
    has_last_round_ = false;
    total_observed_ = 0;
}

void MachineAI::observe(RpsMove player_move, RpsMove machine_move, RpsOutcome outcome) {
    if (!rps_is_valid_move(player_move)) {
        return;
    }

    const std::size_t n = recent_moves_.size();
    if (n >= 1) {
        const int prev1 = static_cast<int>(recent_moves_[n - 1]);
        markov1_[prev1][static_cast<int>(player_move)] += 1;
    }
    if (n >= 2) {
        const int prev2 = static_cast<int>(recent_moves_[n - 2]);
        const int prev1 = static_cast<int>(recent_moves_[n - 1]);
        markov2_[prev2][prev1][static_cast<int>(player_move)] += 1;
    }

    move_counts_[static_cast<int>(player_move)] += 1;
    total_observed_ += 1;

    recent_moves_.push_back(player_move);
    while (recent_moves_.size() > kMaxHistory) {
        recent_moves_.pop_front();
    }

    last_player_move_ = player_move;
    last_machine_move_ = machine_move;
    last_outcome_ = outcome;
    has_last_round_ = true;
}

void MachineAI::import_history(const std::array<int, 3>& move_counts,
                               const std::array<std::array<int, 3>, 3>& markov1,
                               const std::vector<int>& recent_moves) {
    reset_history();
    for (int i = 0; i < RPS_MOVE_COUNT; ++i) {
        move_counts_[i] = std::max(0, move_counts[i]);
        total_observed_ += move_counts_[i];
    }
    for (int i = 0; i < RPS_MOVE_COUNT; ++i) {
        for (int j = 0; j < RPS_MOVE_COUNT; ++j) {
            markov1_[i][j] = std::max(0, markov1[i][j]);
        }
    }

    for (int raw : recent_moves) {
        RpsMove m = static_cast<RpsMove>(raw);
        if (!rps_is_valid_move(m)) {
            continue;
        }
        const std::size_t n = recent_moves_.size();
        if (n >= 2) {
            const int prev2 = static_cast<int>(recent_moves_[n - 2]);
            const int prev1 = static_cast<int>(recent_moves_[n - 1]);
            markov2_[prev2][prev1][static_cast<int>(m)] += 1;
        }
        recent_moves_.push_back(m);
        while (recent_moves_.size() > kMaxHistory) {
            recent_moves_.pop_front();
        }
        last_player_move_ = m;
    }
}

std::vector<int> MachineAI::export_recent_moves(std::size_t max_items) const {
    std::vector<int> out;
    if (recent_moves_.empty() || max_items == 0) {
        return out;
    }
    const std::size_t start =
        (recent_moves_.size() > max_items) ? (recent_moves_.size() - max_items) : 0;
    out.reserve(recent_moves_.size() - start);
    for (std::size_t i = start; i < recent_moves_.size(); ++i) {
        out.push_back(static_cast<int>(recent_moves_[i]));
    }
    return out;
}

int MachineAI::rand_range(int max_exclusive) {
    if (max_exclusive <= 1) {
        return 0;
    }
    return static_cast<int>(rps_xorshift32(&rng_state_) % static_cast<unsigned int>(max_exclusive));
}

RpsMove MachineAI::random_move() {
    return static_cast<RpsMove>(rand_range(RPS_MOVE_COUNT));
}

RpsMove MachineAI::predict_frequency(bool recency_weighted, int& confidence_pct) const {
    std::array<double, 3> scores{{0.0, 0.0, 0.0}};

    if (recency_weighted && !recent_moves_.empty()) {
        double weight = 1.0;
        const std::size_t window = std::min<std::size_t>(recent_moves_.size(), 24);
        for (std::size_t i = 0; i < window; ++i) {
            const RpsMove m = recent_moves_[recent_moves_.size() - 1 - i];
            scores[static_cast<int>(m)] += weight;
            weight *= 0.88;
        }
    } else {
        for (int i = 0; i < RPS_MOVE_COUNT; ++i) {
            scores[i] = static_cast<double>(move_counts_[i]);
        }
    }

    if (sum3(scores) <= 1e-9) {
        confidence_pct = 0;
        return RPS_ROCK;
    }

    confidence_pct = normalize_confidence(scores);
    return static_cast<RpsMove>(argmax3(scores, 0));
}

RpsMove MachineAI::predict_markov1(int& confidence_pct) const {
    if (recent_moves_.empty()) {
        confidence_pct = 0;
        return RPS_ROCK;
    }
    const int prev1 = static_cast<int>(recent_moves_.back());
    std::array<double, 3> scores{{
        static_cast<double>(markov1_[prev1][0]),
        static_cast<double>(markov1_[prev1][1]),
        static_cast<double>(markov1_[prev1][2]),
    }};
    if (sum3(scores) <= 1e-9) {
        confidence_pct = 0;
        return RPS_ROCK;
    }
    confidence_pct = normalize_confidence(scores);
    return static_cast<RpsMove>(argmax3(scores, prev1));
}

RpsMove MachineAI::predict_markov2(int& confidence_pct) const {
    const std::size_t n = recent_moves_.size();
    if (n < 2) {
        confidence_pct = 0;
        return RPS_ROCK;
    }
    const int prev2 = static_cast<int>(recent_moves_[n - 2]);
    const int prev1 = static_cast<int>(recent_moves_[n - 1]);
    std::array<double, 3> scores{{
        static_cast<double>(markov2_[prev2][prev1][0]),
        static_cast<double>(markov2_[prev2][prev1][1]),
        static_cast<double>(markov2_[prev2][prev1][2]),
    }};
    if (sum3(scores) <= 1e-9) {
        confidence_pct = 0;
        return RPS_ROCK;
    }
    confidence_pct = normalize_confidence(scores);
    return static_cast<RpsMove>(argmax3(scores, prev1));
}

RpsMove MachineAI::predict_suffix_match(std::size_t max_order, int& confidence_pct) const {
    const std::size_t n = recent_moves_.size();
    if (n < 2) {
        confidence_pct = 0;
        return RPS_ROCK;
    }

    const std::size_t upper = std::min(max_order, n - 1);
    for (std::size_t order = upper; order >= 1; --order) {
        std::array<double, 3> scores{{0.0, 0.0, 0.0}};
        int matches = 0;
        for (std::size_t start = 0; start + order < n; ++start) {
            bool equal = true;
            for (std::size_t k = 0; k < order; ++k) {
                if (recent_moves_[start + k] != recent_moves_[n - order + k]) {
                    equal = false;
                    break;
                }
            }
            if (equal) {
                const RpsMove next_move = recent_moves_[start + order];
                // Newer matches carry slightly more weight than older matches.
                const double recency = 1.0 + (static_cast<double>(start) / static_cast<double>(n));
                scores[static_cast<int>(next_move)] += recency;
                matches += 1;
            }
        }
        if (matches >= 1) {
            confidence_pct = normalize_confidence(scores);
            // Boost confidence slightly for longer pattern matches.
            if (order >= 2) {
                confidence_pct = clamp_int(confidence_pct + static_cast<int>(order * 4), 0, 100);
            }
            return static_cast<RpsMove>(argmax3(scores, static_cast<int>(recent_moves_.back())));
        }
    }

    confidence_pct = 0;
    return RPS_ROCK;
}

RpsMove MachineAI::predict_wsls(int& confidence_pct) const {
    if (!has_last_round_ || !rps_is_valid_move(last_player_move_)) {
        confidence_pct = 0;
        return RPS_ROCK;
    }
    // Classic Win-Stay / Lose-Shift psychology.
    if (last_outcome_ == RPS_WIN) {
        confidence_pct = 55;
        return last_player_move_;
    }
    if (last_outcome_ == RPS_LOSE) {
        confidence_pct = 52;
        return rps_counter_move(last_machine_move_);
    }
    confidence_pct = 40;
    return rps_counter_move(last_player_move_);
}

RpsMove MachineAI::predict_ensemble(int level, std::string& strategy_name, int& confidence_pct) const {
    std::array<double, 3> vote{{0.0, 0.0, 0.0}};

    auto add_vote = [&](RpsMove move, int conf, double weight) {
        if (conf > 0 && rps_is_valid_move(move)) {
            vote[static_cast<int>(move)] += (static_cast<double>(conf) / 100.0) * weight;
        }
    };

    int c_freq = 0;
    RpsMove p_freq = predict_frequency(level >= 171, c_freq);
    add_vote(p_freq, c_freq, (level >= 221) ? 1.0 : 1.2);

    int c_m1 = 0;
    RpsMove p_m1 = predict_markov1(c_m1);
    add_vote(p_m1, c_m1, (level >= 221) ? 1.8 : 1.5);

    int c_wsls = 0;
    RpsMove p_wsls = predict_wsls(c_wsls);
    add_vote(p_wsls, c_wsls, (level >= 221) ? 0.8 : 1.0);

    if (level >= 171) {
        int c_m2 = 0;
        RpsMove p_m2 = predict_markov2(c_m2);
        add_vote(p_m2, c_m2, 2.3);
    }

    if (level >= 221) {
        const std::size_t order = (level == RPS_SECRET_LEVEL) ? 6 : 4;
        int c_suf = 0;
        RpsMove p_suf = predict_suffix_match(order, c_suf);
        add_vote(p_suf, c_suf, (level == RPS_SECRET_LEVEL) ? 3.5 : 2.6);
    }

    if (sum3(vote) <= 1e-9) {
        // Cold-start opening: humans slightly favor Piedra on round 1.
        strategy_name = (level == RPS_SECRET_LEVEL) ? "OMEGA Apertura" : "Apertura";
        confidence_pct = (level == RPS_SECRET_LEVEL) ? 45 : 33;
        return RPS_ROCK;
    }

    confidence_pct = normalize_confidence(vote);
    strategy_name = (level == RPS_SECRET_LEVEL) ? "OMEGA Ensemble" : "Ensemble Adaptativo";
    return static_cast<RpsMove>(argmax3(vote, static_cast<int>(p_freq)));
}

AiDecision MachineAI::decide(int level) {
    level = clamp_int(level, 1, RPS_SECRET_LEVEL);
    AiDecision d;

    if (level <= 25) {
        // Tier 1: Novato (1-25)
        // Friendly opening tiers; occasionally plays into the player's last move.
        const int counter_chance = 5 + ((level - 1) * 14) / 24;   // 5% -> 19%
        const int mistake_chance = 28 - ((level - 1) * 16) / 24;  // 28% -> 12%
        d.counter_chance_pct = counter_chance;

        if (rps_is_valid_move(last_player_move_)) {
            d.predicted_player = last_player_move_;
            d.confidence_pct = 25;
        } else {
            d.predicted_player = random_move();
            d.confidence_pct = 0;
        }

        const int roll = rand_range(100);
        if (roll < counter_chance && rps_is_valid_move(last_player_move_)) {
            d.strategy = "Reaccion basica";
            d.move = rps_counter_move(last_player_move_);
        } else if (roll < counter_chance + mistake_chance && rps_is_valid_move(last_player_move_)) {
            d.strategy = "Impulsivo (falla)";
            d.move = rps_losing_move(last_player_move_);
        } else {
            d.strategy = "Aleatorio";
            d.move = random_move();
        }
        return d;
    }

    if (level <= 60) {
        // Tier 2: Aprendiz (26-60)
        const int counter_chance = 22 + ((level - 26) * 20) / 34;  // 22% -> 42%
        d.counter_chance_pct = counter_chance;

        int conf = 0;
        RpsMove pred = predict_frequency(false, conf);
        if (conf == 0 && rps_is_valid_move(last_player_move_)) {
            pred = last_player_move_;
            conf = 30;
        }
        d.predicted_player = pred;
        d.confidence_pct = conf;

        if (rand_range(100) < counter_chance && conf > 0) {
            d.strategy = "Frecuencia simple";
            d.move = rps_counter_move(pred);
        } else {
            d.strategy = "Aleatorio";
            d.move = random_move();
        }
        return d;
    }

    if (level <= 110) {
        // Tier 3: Tactico (61-110)
        const int counter_chance = 44 + ((level - 61) * 18) / 49;  // 44% -> 62%
        d.counter_chance_pct = counter_chance;

        int c_freq = 0;
        int c_wsls = 0;
        RpsMove p_freq = predict_frequency(false, c_freq);
        RpsMove p_wsls = predict_wsls(c_wsls);

        RpsMove pred = (c_wsls > c_freq) ? p_wsls : p_freq;
        int conf = std::max(c_freq, c_wsls);
        std::string strat = (c_wsls > c_freq) ? "Psicologia WSLS" : "Frecuencia acumulada";

        d.predicted_player = pred;
        d.confidence_pct = conf;

        if (rand_range(100) < counter_chance && conf > 0) {
            d.strategy = strat;
            d.move = rps_counter_move(pred);
        } else {
            d.strategy = "Ruido tactico";
            d.move = random_move();
        }
        return d;
    }

    if (level <= 170) {
        // Tier 4: Estratega (111-170)
        const int counter_chance = 63 + ((level - 111) * 13) / 59;  // 63% -> 76%
        d.counter_chance_pct = counter_chance;

        std::string strat;
        int conf = 0;
        RpsMove pred = predict_ensemble(level, strat, conf);
        d.predicted_player = pred;
        d.confidence_pct = conf;

        if (rand_range(100) < counter_chance) {
            d.strategy = strat;
            d.move = rps_counter_move(pred);
        } else {
            d.strategy = "Engano";
            d.move = random_move();
        }
        return d;
    }

    if (level <= 220) {
        // Tier 5: Maestro (171-220)
        const int counter_chance = 77 + ((level - 171) * 10) / 49;  // 77% -> 87%
        d.counter_chance_pct = counter_chance;

        std::string strat;
        int conf = 0;
        RpsMove pred = predict_ensemble(level, strat, conf);
        d.predicted_player = pred;
        d.confidence_pct = conf;

        if (rand_range(100) < counter_chance) {
            d.strategy = "Markov-2 + " + strat;
            d.move = rps_counter_move(pred);
        } else {
            d.strategy = "Variacion maestra";
            d.move = random_move();
        }
        return d;
    }

    if (level <= RPS_TOTAL_LEVELS) {
        // Tier 6: Gran Maestro (221-255)
        const int counter_chance = 88 + ((level - 221) * 6) / 34;  // 88% -> 94%
        d.counter_chance_pct = counter_chance;

        std::string strat;
        int conf = 0;
        RpsMove pred = predict_ensemble(level, strat, conf);
        d.predicted_player = pred;
        d.confidence_pct = conf;

        if (rand_range(100) < counter_chance) {
            d.strategy = "Patron + " + strat;
            d.move = rps_counter_move(pred);
        } else {
            d.strategy = "Desvio estrategico";
            d.move = random_move();
        }
        return d;
    }

    // Secret Level 256: OMEGA-256 (Maximum Difficulty)
    d.counter_chance_pct = 96;
    std::string strat;
    int conf = 0;
    RpsMove pred = predict_ensemble(RPS_SECRET_LEVEL, strat, conf);
    d.predicted_player = pred;
    d.confidence_pct = conf;

    if (rand_range(100) < d.counter_chance_pct) {
        d.strategy = strat;
        d.move = rps_counter_move(pred);
    } else {
        d.strategy = "OMEGA Ruido minimo";
        d.move = random_move();
    }
    return d;
}

}  // namespace rps
