#ifndef RPS_CORE_H
#define RPS_CORE_H

#ifdef __cplusplus
extern "C" {
#endif

#define RPS_TOTAL_LEVELS 255
#define RPS_SECRET_LEVEL 256

typedef enum RpsMove {
    RPS_MOVE_INVALID = -1,
    RPS_ROCK = 0,
    RPS_PAPER = 1,
    RPS_SCISSORS = 2,
    RPS_MOVE_COUNT = 3
} RpsMove;

typedef enum RpsOutcome {
    RPS_WIN = 0,
    RPS_LOSE = 1,
    RPS_DRAW = 2
} RpsOutcome;

typedef struct RpsMatchResult {
    RpsMove player_move;
    RpsMove machine_move;
    RpsOutcome outcome;
} RpsMatchResult;

int rps_is_valid_move(RpsMove move);
int rps_is_valid_level(int level);
int rps_is_secret_level(int level);

RpsOutcome rps_evaluate(RpsMove player, RpsMove machine);
RpsMove rps_counter_move(RpsMove move);
RpsMove rps_losing_move(RpsMove move);
RpsMatchResult rps_play_round(RpsMove player, RpsMove machine);

RpsMove rps_parse_move(const char *input);

const char *rps_move_name_es(RpsMove move);
const char *rps_outcome_name_es(RpsOutcome outcome);
const char *rps_tier_name_es(int level);

unsigned int rps_xorshift32(unsigned int *state);

#ifdef __cplusplus
}
#endif

#endif /* RPS_CORE_H */
