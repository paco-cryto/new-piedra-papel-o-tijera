#ifndef RPS_GAME_HPP
#define RPS_GAME_HPP

#include "ai.hpp"
#include "save.hpp"

#include <string>

namespace rps {

struct GameConfig {
    bool debug_mode = false;
    std::string save_path = "savegame.dat";
};

class Game {
public:
    explicit Game(GameConfig config);
    int run();

private:
    GameConfig config_;
    SaveData save_;
    MachineAI ai_;
    bool use_color_ = false;
    bool show_ai_telemetry_ = false;

    std::string color(const char* ansi_code) const;
    std::string reset_color() const;

    void print_banner() const;
    void print_menu() const;
    void print_move_art(RpsMove player, RpsMove machine) const;
    void print_stats() const;

    bool read_line(std::string& out) const;
    void persist_state();

    // Plays a level (1..256). Returns true if the user wants to keep playing the next level.
    void play_campaign_from(int start_level);
    // Returns true on player victory, false on defeat or exit to menu.
    // Sets `returned_to_menu` to true if player aborted back to the menu.
    bool play_single_level(int level, bool& returned_to_menu);

    void menu_select_level();
    void menu_reset_progress();
    void menu_debug_tools();
    void debug_run_simulation();
    void debug_show_ai_memory() const;
};

}  // namespace rps

#endif  // RPS_GAME_HPP
