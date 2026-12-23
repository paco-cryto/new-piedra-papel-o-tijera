#ifndef RPS_AI_HPP
#define RPS_AI_HPP

#include "rps_core.h"

#include <array>
#include <deque>
#include <string>
#include <vector>

namespace rps {

struct AiDecision {
    RpsMove move = RPS_ROCK;
    RpsMove predicted_player = RPS_ROCK;
    std::string strategy;
    int confidence_pct = 0;
    int counter_chance_pct = 0;
};

class MachineAI {
public:
    explicit MachineAI(unsigned int seed = 0u);

    void reseed(unsigned int seed);
    void reset_history();

    void observe(RpsMove player_move, RpsMove machine_move, RpsOutcome outcome);
    void import_history(const std::array<int, 3>& move_counts,
                        const std::array<std::array<int, 3>, 3>& markov1,
                        const std::vector<int>& recent_moves);

    AiDecision decide(int level);

    const std::array<int, 3>& move_counts() const { return move_counts_; }
    const std::array<std::array<int, 3>, 3>& markov1() const { return markov1_; }
    std::vector<int> export_recent_moves(std::size_t max_items = 32) const;
    int total_observed() const { return total_observed_; }

private:
    unsigned int rng_state_ = 0u;

    std::array<int, 3> move_counts_{{0, 0, 0}};
    std::array<std::array<int, 3>, 3> markov1_{};
    std::array<std::array<std::array<int, 3>, 3>, 3> markov2_{};
    std::deque<RpsMove> recent_moves_;

    RpsMove last_player_move_ = RPS_MOVE_INVALID;
    RpsMove last_machine_move_ = RPS_MOVE_INVALID;
    RpsOutcome last_outcome_ = RPS_DRAW;
    bool has_last_round_ = false;
    int total_observed_ = 0;

    static constexpr std::size_t kMaxHistory = 64;

    int rand_range(int max_exclusive);
    RpsMove random_move();

    RpsMove predict_frequency(bool recency_weighted, int& confidence_pct) const;
    RpsMove predict_markov1(int& confidence_pct) const;
    RpsMove predict_markov2(int& confidence_pct) const;
    RpsMove predict_suffix_match(std::size_t max_order, int& confidence_pct) const;
    RpsMove predict_wsls(int& confidence_pct) const;
    RpsMove predict_ensemble(int level, std::string& strategy_name, int& confidence_pct) const;
};

}  // namespace rps

#endif  // RPS_AI_HPP
