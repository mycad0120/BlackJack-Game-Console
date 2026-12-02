#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "game.h"
#include "audio.h"

#define INITIAL_BALANCE 1000
typedef enum{
    MAKE_BET,
    PLAYER_TURN,
    DEALER_TURN,
    ROUND_OVER,
    GAME_OVER
} game_states;

game_states game_state = MAKE_BET;
int balance = INITIAL_BALANCE;
int bet = 0;

//start game
void init_game(){
    game_state = MAKE_BET;
    balance = INITIAL_BALANCE;
    bet = 0;

    printf("Game Start\n");
    printf("Initial Balance: %d\n", INITIAL_BALANCE);
    printf("Enter your bet and press # to confirm: \n");

}

void betting(char key){
    if(key >= '0' && key <= '9'){
        bet = bet * 10 + (key - '0');
        printf("Current Bet: %d\n", bet);
    }
    else if (key == '*'){
        bet = 0;
        printf("Bet Cleared.\n")
    }
    else if (key == '#'){
        if(bet <= 0){
            printf("Bet cannot be 0 or lower.\n");
            return;
        }
        else if (bet > balance){
            printf("You don't have enough balance to bet, try again.\n");
            return;
        }
        else{
            balance = balance - bet;
            printf("Final Bet: %d\nCurrent Blance: %d", bet, balance);
            start_round();
        }
    }
}

void random_cards(){
    
}

void start_round(){
    
    player_turn();
}

void player_turn(key){
     if(key == 'A')
        printf("Pressed: HIT\n");
    else if(key == 'B')
        printf("Pressed: STAND\n");
    else if(key == 'C')
        printf("Pressed: DOUBLE\n");
    else if(key == 'D')
        printf("Pressed: SPLIT\n");
    else if(key == '*')
        printf("Pressed: CLEAR\n");
    else if(key == '#')
        printf("Pressed: ENTER\n");
}

void dealer_turn(){

}

