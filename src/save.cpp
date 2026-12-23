#include "save.hpp"

#include "rps_core.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace rps {

namespace {

int parse_int(const std::string& value, int fallback) {
    try {
        std::size_t pos = 0;
        int v = std::stoi(value, &pos);
        if (pos == value.size()) {
            return v;
        }
    } catch (...) {
    }
    return fallback;
}

bool parse_bool(const std::string& value, bool fallback) {
    if (value == "1" || value == "true") return true;
    if (value == "0" || value == "false") return false;
    return fallback;
}

void sanitize_save(SaveData& data) {
    data.current_level = std::clamp(data.current_level, 1, RPS_TOTAL_LEVELS);
    data.highest_level_cleared = std::clamp(data.highest_level_cleared, 0, RPS_TOTAL_LEVELS);

    if (data.highest_level_cleared >= RPS_TOTAL_LEVELS) {
        data.campaign_completed = true;
        data.secret_unlocked = true;
    }
    if (data.campaign_completed) {
        data.secret_unlocked = true;
    }
    if (data.secret_beaten) {
        data.secret_unlocked = true;
    }

    data.wins = std::max(0, data.wins);
    data.losses = std::max(0, data.losses);
    data.draws = std::max(0, data.draws);
    data.total_rounds = std::max(0, data.total_rounds);
    data.current_streak = std::max(0, data.current_streak);
    data.best_streak = std::max(data.current_streak, data.best_streak);

    for (int i = 0; i < RPS_MOVE_COUNT; ++i) {
        data.player_move_counts[i] = std::max(0, data.player_move_counts[i]);
        for (int j = 0; j < RPS_MOVE_COUNT; ++j) {
            data.player_markov1[i][j] = std::max(0, data.player_markov1[i][j]);
        }
    }

    std::vector<int> cleaned;
    cleaned.reserve(data.recent_player_moves.size());
    for (int m : data.recent_player_moves) {
        if (m >= 0 && m < RPS_MOVE_COUNT) {
            cleaned.push_back(m);
        }
    }
    if (cleaned.size() > 32) {
        cleaned.erase(cleaned.begin(), cleaned.end() - 32);
    }
    data.recent_player_moves = std::move(cleaned);
}

}  // namespace

SaveData default_save() {
    SaveData data;
    for (auto& row : data.player_markov1) {
        row = {{0, 0, 0}};
    }
    return data;
}

bool load_save(const std::string& path, SaveData& out) {
    out = default_save();
    std::ifstream in(path);
    if (!in.is_open()) {
        return false;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, eq);
        const std::string val = line.substr(eq + 1);

        if (key == "current_level") {
            out.current_level = parse_int(val, out.current_level);
        } else if (key == "highest_level_cleared") {
            out.highest_level_cleared = parse_int(val, out.highest_level_cleared);
        } else if (key == "campaign_completed") {
            out.campaign_completed = parse_bool(val, out.campaign_completed);
        } else if (key == "secret_unlocked") {
            out.secret_unlocked = parse_bool(val, out.secret_unlocked);
        } else if (key == "secret_beaten") {
            out.secret_beaten = parse_bool(val, out.secret_beaten);
        } else if (key == "wins") {
            out.wins = parse_int(val, out.wins);
        } else if (key == "losses") {
            out.losses = parse_int(val, out.losses);
        } else if (key == "draws") {
            out.draws = parse_int(val, out.draws);
        } else if (key == "total_rounds") {
            out.total_rounds = parse_int(val, out.total_rounds);
        } else if (key == "current_streak") {
            out.current_streak = parse_int(val, out.current_streak);
        } else if (key == "best_streak") {
            out.best_streak = parse_int(val, out.best_streak);
        } else if (key == "move_counts") {
            std::istringstream iss(val);
            for (int i = 0; i < RPS_MOVE_COUNT; ++i) {
                int c = 0;
                if (iss >> c) {
                    out.player_move_counts[i] = c;
                }
            }
        } else if (key.rfind("markov1_", 0) == 0 && key.size() == 9) {
            const int row = key[8] - '0';
            if (row >= 0 && row < RPS_MOVE_COUNT) {
                std::istringstream iss(val);
                for (int j = 0; j < RPS_MOVE_COUNT; ++j) {
                    int c = 0;
                    if (iss >> c) {
                        out.player_markov1[row][j] = c;
                    }
                }
            }
        } else if (key == "recent_moves") {
            out.recent_player_moves.clear();
            std::istringstream iss(val);
            int m = 0;
            while (iss >> m) {
                out.recent_player_moves.push_back(m);
            }
        }
    }

    sanitize_save(out);
    return true;
}

bool write_save(const std::string& path, const SaveData& raw) {
    SaveData data = raw;
    sanitize_save(data);

    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "# Guardado de Piedra, Papel o Tijera (255 + 1 niveles)\n";
    out << "current_level=" << data.current_level << '\n';
    out << "highest_level_cleared=" << data.highest_level_cleared << '\n';
    out << "campaign_completed=" << (data.campaign_completed ? 1 : 0) << '\n';
    out << "secret_unlocked=" << (data.secret_unlocked ? 1 : 0) << '\n';
    out << "secret_beaten=" << (data.secret_beaten ? 1 : 0) << '\n';
    out << "wins=" << data.wins << '\n';
    out << "losses=" << data.losses << '\n';
    out << "draws=" << data.draws << '\n';
    out << "total_rounds=" << data.total_rounds << '\n';
    out << "current_streak=" << data.current_streak << '\n';
    out << "best_streak=" << data.best_streak << '\n';

    out << "move_counts="
        << data.player_move_counts[0] << ' '
        << data.player_move_counts[1] << ' '
        << data.player_move_counts[2] << '\n';

    for (int i = 0; i < RPS_MOVE_COUNT; ++i) {
        out << "markov1_" << i << '='
            << data.player_markov1[i][0] << ' '
            << data.player_markov1[i][1] << ' '
            << data.player_markov1[i][2] << '\n';
    }

    out << "recent_moves=";
    for (std::size_t i = 0; i < data.recent_player_moves.size(); ++i) {
        if (i > 0) out << ' ';
        out << data.recent_player_moves[i];
    }
    out << '\n';

    return out.good();
}

int max_selectable_level(const SaveData& data, bool debug_mode) {
    if (debug_mode) {
        return RPS_SECRET_LEVEL;
    }
    if (data.secret_unlocked || data.campaign_completed) {
        return RPS_SECRET_LEVEL;
    }
    return std::clamp(std::max(data.current_level, data.highest_level_cleared + 1), 1, RPS_TOTAL_LEVELS);
}

}  // namespace rps
