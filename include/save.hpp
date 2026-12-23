#ifndef RPS_SAVE_HPP
#define RPS_SAVE_HPP

#include <array>
#include <string>
#include <vector>

namespace rps {

struct SaveData {
    int current_level = 1;
    int highest_level_cleared = 0;
    bool campaign_completed = false;
    bool secret_unlocked = false;
    bool secret_beaten = false;

    int wins = 0;
    int losses = 0;
    int draws = 0;
    int total_rounds = 0;
    int current_streak = 0;
    int best_streak = 0;

    std::array<int, 3> player_move_counts{{0, 0, 0}};
    std::array<std::array<int, 3>, 3> player_markov1{};
    std::vector<int> recent_player_moves;
};

SaveData default_save();
bool load_save(const std::string& path, SaveData& out);
bool write_save(const std::string& path, const SaveData& data);
int max_selectable_level(const SaveData& data, bool debug_mode);

}  // namespace rps

#endif  // RPS_SAVE_HPP
