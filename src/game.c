#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "game.h"
#include "audio.h"

#define INITIAL_BALANCE 20
typedef enum{
    MAKE_BET,
    PLAYER_TURN,
    DEALER_TURN,
    ROUND_OVER,
    GAME_OVER
} game_states;

typedef struct {int num; int type;} cards;

cards cards_displayed[52];
int cards_count = 0; // total cards displayed player+dealer

cards player_cards[52];
int cards_count_player = 0;
cards dealer_cards[52];
int cards_count_dealer = 0;

game_states game_state = MAKE_BET;
int balance = INITIAL_BALANCE;
int bet = 0;
int valid=0;
int round_end = 0;

int sum_dealer_cards = 0;
int sum_player_cards = 0;

//player win: 1; player lose: -1; push: 2
int result = 0;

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
        printf("Bet Cleared.\n");
    }
    else if (key == '#'){
        if(bet <= 0){
            printf("Bet cannot be 0 or lower.\n");
            return;
        }
        else if (bet <5){
            printf("Bet cannot be less than 5.\n");
        }
        else if (bet > balance){
            printf("You don't have enough balance to bet, try again.\n");
            return;
        }
        else{
            balance = balance - bet;
            printf("Final Bet: %d\nCurrent Blance: %d", bet, balance);
            start_round(key);
        }
    }
}

//generate random cards
int random_cards(cards *new_card){
    if(cards_count >=52){
        return 0;
    }

    cards new;
    int duplicate;
    do{
        duplicate = 0;
        new.num = (rand() % 13) + 1;
        new.type = (rand() % 4) + 1;

        for(int i=0; i < cards_count; i++){
            if(new.num == cards_displayed[i].num && new.type == cards_displayed[i].type){
                duplicate = 1;
                break;
            }
        }

    }while(duplicate == 1);

    * new_card = new;

    cards_displayed[cards_count] = new;
    cards_count++;
    return 1;
}

//process for each round
void start_round(char key){
    
    while(valid == 0){
        player_turn(key, valid);
    }

    

    
}

//HIT
void hit_move(cards * new){
    //generate another random card
    random_cards(new);
    //add sound and display TO DO

}

// stand
void stand_move(){
//reveal the dealer's other card, display, TO DO


}

void compare_cards(){
    int len_player_cards = 0;
    int len_dealer_cards = 0;
    len_player_cards = sizeof(player_cards) / sizeof(player_cards[0]);
    len_dealer_cards = sizeof(dealer_cards) / sizeof(dealer_cards[0]);

    for(int i=0; i<len_player_cards; i++){
        sum_player_cards += player_cards[i].num;
    }

    for(int i=0; i<len_dealer_cards; i++){
        sum_dealer_cards += dealer_cards[i].num;
    }

    if(sum_player_cards > 21){
        result = -1;
    }
    else if (sum_dealer_cards == sum_player_cards){
        result = 2; //push
    }
    //Can we simplify the rule? when both have 21, it's just push no matter Ace or not?
    else if (sum_player_cards > sum_dealer_cards){
        result = 1;
    }
}
//player input to stand/hit...
void player_turn(char key, int valid){
    
    //initial two cards
    random_cards(&player_cards[0]);
    random_cards(&player_cards[1]);
    cards_count_player = 2;
    if(key == 'A'){
        valid=1;
        hit_move(&player_cards[cards_count_player]);
        cards_count_player++;
        printf("Pressed: HIT\n");

    }
    else if(key == 'B'){
        valid=1;
        stand_move();
        printf("Pressed: STAND\n");
    }
    else if(key == 'C'){
        valid=1;
        printf("Pressed: DOUBLE\n");
    }
    else if(key == 'D'){
        valid=1;
        printf("Pressed: SPLIT\n");
    }
    else if(key == '*'){
        valid=1;
        printf("Pressed: CLEAR\n");
    }
    else if(key == '#'){
        valid=1;
        printf("Pressed: ENTER\n");
    }
    else{
        valid=0;
        printf("Please enter a move.\n");
    }
}

void dealer_turn(){
    random_cards(&dealer_cards[0]);
    random_cards(&dealer_cards[1]);
    cards_count_dealer = 2;   
    
    sum_dealer_cards = dealer_cards[0] + dealer_cards[1];

    if(sum_dealer_cards <= 16){
        hit_move(&dealer_cards);
        return;
    }
    else{
        stand_move(&dealer_cards);
        return;
    }

}

void end_round(){
    if(result != 0){

    }
}

