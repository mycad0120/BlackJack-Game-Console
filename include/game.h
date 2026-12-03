#ifndef GAME_H
#define GAME_H

typedef enum {
    MAKE_BET,
    PLAYER_TURN,
    DEALER_TURN,
    ROUND_OVER,
    GAME_OVER
} game_states;

extern game_states game_state;

void init_game(void);
void betting(char key);
void player_turn(char key);
void dealer_turn(void);
void end_round(void);
void end_game(void);

#endif