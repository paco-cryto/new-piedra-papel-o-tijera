#include "rps_core.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

int rps_is_valid_move(RpsMove move) {
    return move == RPS_ROCK || move == RPS_PAPER || move == RPS_SCISSORS;
}

int rps_is_valid_level(int level) {
    return level >= 1 && level <= RPS_SECRET_LEVEL;
}

int rps_is_secret_level(int level) {
    return level == RPS_SECRET_LEVEL;
}

RpsOutcome rps_evaluate(RpsMove player, RpsMove machine) {
    if (player == machine) {
        return RPS_DRAW;
    }
    if ((player == RPS_ROCK && machine == RPS_SCISSORS) ||
        (player == RPS_PAPER && machine == RPS_ROCK) ||
        (player == RPS_SCISSORS && machine == RPS_PAPER)) {
        return RPS_WIN;
    }
    return RPS_LOSE;
}

RpsMove rps_counter_move(RpsMove move) {
    switch (move) {
        case RPS_ROCK:
            return RPS_PAPER;
        case RPS_PAPER:
            return RPS_SCISSORS;
        case RPS_SCISSORS:
            return RPS_ROCK;
        default:
            return RPS_MOVE_INVALID;
    }
}

RpsMove rps_losing_move(RpsMove move) {
    switch (move) {
        case RPS_ROCK:
            return RPS_SCISSORS;
        case RPS_PAPER:
            return RPS_ROCK;
        case RPS_SCISSORS:
            return RPS_PAPER;
        default:
            return RPS_MOVE_INVALID;
    }
}

RpsMatchResult rps_play_round(RpsMove player, RpsMove machine) {
    RpsMatchResult result;
    result.player_move = player;
    result.machine_move = machine;
    result.outcome = rps_evaluate(player, machine);
    return result;
}

static int equals_ignore_case(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

RpsMove rps_parse_move(const char *input) {
    char buf[32];
    size_t len = 0;
    const char *start = input;
    const char *end = NULL;

    if (input == NULL) {
        return RPS_MOVE_INVALID;
    }

    while (*start != '\0' && isspace((unsigned char)*start)) {
        ++start;
    }
    if (*start == '\0') {
        return RPS_MOVE_INVALID;
    }

    end = start + strlen(start);
    while (end > start && isspace((unsigned char)*(end - 1))) {
        --end;
    }

    len = (size_t)(end - start);
    if (len == 0 || len >= sizeof(buf)) {
        return RPS_MOVE_INVALID;
    }

    memcpy(buf, start, len);
    buf[len] = '\0';

    if (equals_ignore_case(buf, "1") ||
        equals_ignore_case(buf, "r") ||
        equals_ignore_case(buf, "piedra")) {
        return RPS_ROCK;
    }
    if (equals_ignore_case(buf, "2") ||
        equals_ignore_case(buf, "p") ||
        equals_ignore_case(buf, "papel")) {
        return RPS_PAPER;
    }
    if (equals_ignore_case(buf, "3") ||
        equals_ignore_case(buf, "t") ||
        equals_ignore_case(buf, "tijera") ||
        equals_ignore_case(buf, "tijeras")) {
        return RPS_SCISSORS;
    }

    return RPS_MOVE_INVALID;
}

const char *rps_move_name_es(RpsMove move) {
    switch (move) {
        case RPS_ROCK:
            return "Piedra";
        case RPS_PAPER:
            return "Papel";
        case RPS_SCISSORS:
            return "Tijera";
        default:
            return "Invalido";
    }
}

const char *rps_outcome_name_es(RpsOutcome outcome) {
    switch (outcome) {
        case RPS_WIN:
            return "VICTORIA";
        case RPS_LOSE:
            return "DERROTA";
        case RPS_DRAW:
            return "EMPATE";
        default:
            return "DESCONOCIDO";
    }
}

const char *rps_tier_name_es(int level) {
    if (level <= 0) {
        return "Desconocido";
    }
    if (level <= 25) {
        return "Novato";
    }
    if (level <= 60) {
        return "Aprendiz";
    }
    if (level <= 110) {
        return "Tactico";
    }
    if (level <= 170) {
        return "Estratega";
    }
    if (level <= 220) {
        return "Maestro";
    }
    if (level <= RPS_TOTAL_LEVELS) {
        return "Gran Maestro";
    }
    if (level == RPS_SECRET_LEVEL) {
        return "OMEGA-256 (Dificultad Maxima)";
    }
    return "Desconocido";
}

unsigned int rps_xorshift32(unsigned int *state) {
    unsigned int x;
    if (state == NULL) {
        return 0u;
    }
    x = *state;
    if (x == 0u) {
        x = 0x9E3779B9u;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}
