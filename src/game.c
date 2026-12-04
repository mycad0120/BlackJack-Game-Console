#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "pwm.h"
#include "keypad.h"
#include "game.h"


#define INITIAL_BALANCE 20

typedef struct {int num; int type;} cards;
static const char *card_char[14] = {"?","A","2","3","4","5","6","7","8","9","10","J","Q","K"};

cards cards_displayed[52];
int cards_count = 0; // total cards displayed player+dealer

cards player_cards[52];
int cards_count_player = 0;
cards dealer_cards[52];
int cards_count_dealer = 0;

game_states game_state = MAKE_BET;
int balance = INITIAL_BALANCE;
int bet = 0;

//split:1 >split, 0 not split
int split = 0; 
//split hand 1 and 2
int current_hand = 1; 
int split_sum = 0;

cards split_card;

//Ace feature
int player_ace = 0;
int dealer_ace = 0;

int sum_dealer_cards = 0;
int sum_player_cards = 0;

//player win: 1; player lose: -1; push: 2
int result = 0;
//game status, 1 win, -1 lost
int game_result = 0;

//player keypad input
char player_choice = '\0';
//start game
void init_game(){
    game_state = MAKE_BET;
    balance = INITIAL_BALANCE;
    bet = 0;
    game_result = 0;
    
    srand(time_us_32());
    printf("\n========================================\n");
    printf("               NEW GAME\n");
    printf("========================================\n");
    play_sound(blackjack, CALC_LENGTH(blackjack));
    printf("Game Start\n");
    
    printf("Initial Balance: %d ", INITIAL_BALANCE);
    printf("Enter your bet and press # to confirm: \n");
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

void print_cards(){
    compare_cards();
    printf("Player cards: "); 

    for(int i = 0; i < cards_count_player; i++){
        printf("%s ", card_char[player_cards[i].num]);
    }
    printf("Sum: %d\n", sum_player_cards);

    printf("Dealer cards: ");
    for(int i = 0; i < cards_count_dealer; i++){
        printf("%s ", card_char[dealer_cards[i].num]);
    }
    printf("Sum: %d\n", sum_dealer_cards);
}

//process for each round
void start_round(){
    //reset val
    cards_count = 0;
    split = 0;
    current_hand = 1;
    split_sum = 0;

    cards_count_dealer = 0;
    cards_count_player = 0;

    sum_dealer_cards = 0;
    sum_player_cards = 0;

    result = 0;
    player_choice = '\0';
    

    random_cards(&player_cards[0]);
    random_cards(&player_cards[1]);
    cards_count_player += 2;

    random_cards(&dealer_cards[0]);
    random_cards(&dealer_cards[1]);
    cards_count_dealer += 2;
    play_sound(deal, CALC_LENGTH(deal));
    
    print_cards();
    printf("Press A (HIT), B (STAND), C (DOUBLE) or D (SPLIT), then # to confirm\n");

    game_state = PLAYER_TURN;
    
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
            bet = 0;
            return;
        }
        else if (bet <5){
            printf("Bet cannot be less than 5.\n");
            bet = 0;
            return;
        }
        else if (bet > balance){
            printf("You don't have enough balance to bet, try again.\n");
            return;
        }
        else{
            balance = balance - bet;
            printf("Final Bet: %d Current Blance: %d\n", bet, balance);
            start_round();
        }
    }
}

//HIT
void hit_move(cards * new){
    //generate another random card
    random_cards(new);
    play_sound(hit, CALC_LENGTH(hit));
    //add sound and display TO DO

}

// stand
void stand_move(){
//reveal the dealer's other cards, display, TO DO
    
    
}

void end_round(){
    if(split){
        int sum_split_cards[2] = {split_sum, sum_player_cards};
        int net_result = 0;

        for(int i = 0; i<2; i++){
            printf("Hand %d Sum: %d", i+1, sum_split_cards[i]);
            if(sum_split_cards[i] >21){
                net_result --;
                printf("Bust\n");
            }
            else if(sum_dealer_cards >21 || sum_split_cards[i] > sum_dealer_cards){
                net_result++;
                balance += bet *2;
                printf("You win\n");
            }
            else if(sum_dealer_cards == sum_split_cards[i]){ 
                printf("Push\n");
                balance += bet;
            }
            else{
                net_result--;
                printf("You lose\n");
            }
        }

        result = (net_result >0) ? 1: (net_result<0) ? -1: 2;

    }
    else{
        printf("Player Sum: %d\nDealer Sum: %d\n", sum_player_cards, sum_dealer_cards);
        if(result == -1){
            printf("Dealer Won\n");
        }
        else if(result == 1){
            printf("Player Won\n");
            balance += bet * 2;
        }
        else if(result == 2){
            printf("Tied\n");
            //does the balance change when it's a tie????????
            balance += bet;
        }
    }

    printf("Current Balance: %d\n", balance);
    
    if(balance >=100){
        game_result = 1;
        game_state = GAME_OVER;
        play_sound(game_win, CALC_LENGTH(game_win));
    }
    else if(balance >= 5){
        bet = 0;
        game_state = MAKE_BET;
        if(result == 1){
            play_sound(round_win, CALC_LENGTH(round_win));
        }
        else if(result == -1){
            play_sound(round_lose, CALC_LENGTH(round_lose));
        }
        else{
            play_sound(push, CALC_LENGTH(push));
        }
        printf("\n----------------------------------------\n");
        printf("               NEW ROUND\n");
        printf("----------------------------------------\n");
        printf("Enter your bet and press # to confirm\n");
    }
    else{
        game_result = -1;
        game_state = GAME_OVER;
        play_sound(game_lose, CALC_LENGTH(game_lose));
    }

    
    
}

void end_game(){
    if(game_result == 1){
        printf("You won the game!\n");
    }
    else if(game_result == -1){
        printf("You lost the game!\n");
    }
    //game_result = 0;
    //init_game();
}

void compare_cards(){
    sum_dealer_cards = 0;
    sum_player_cards = 0;
    player_ace = 0;
    dealer_ace = 0;

    for(int i=0; i< cards_count_player; i++){
        if(player_cards[i].num == 1){
            player_ace++;
            sum_player_cards += 1;
        }
        else if(player_cards[i].num >10){
            sum_player_cards += 10;
        }
        else{
            sum_player_cards += player_cards[i].num;
        }
    }

    for(int i=0; i<cards_count_dealer; i++){
        if(dealer_cards[i].num == 1){
            dealer_ace++;
            sum_dealer_cards += 1;
        }
        else if(dealer_cards[i].num >10){
            sum_dealer_cards += 10;
        }
        else{
            sum_dealer_cards += dealer_cards[i].num;
        }
    }

    if(player_ace > 0 && sum_player_cards + 10<=21){
        sum_player_cards += 10;
    }
    if(dealer_ace > 0 && sum_dealer_cards + 10<=21){
        sum_dealer_cards += 10;
    }


    if(sum_player_cards > 21){
        result = -1;
        
    }
    else if(sum_dealer_cards > 21){
        result = 1;
    }
    else if (sum_dealer_cards == sum_player_cards){
        result = 2; //push
    }
    //Can we simplify the rule? when both have 21, it's just push no matter Ace or not?
    else if (sum_player_cards > sum_dealer_cards){
        result = 1;
    }
    else{
        result = -1;
    }

}

//split feature
void second_hand(){
    split_sum = sum_player_cards;
    player_cards[0] = split_card;

    random_cards(&player_cards[1]);
    cards_count_player = 2;
    current_hand = 2;
    compare_cards(); //updates player sum
    printf("Now playing the second hand\n");
    print_cards();
    printf("Press A (HIT), B (STAND), C (DOUBLE) or D (SPLIT), then # to confirm\n");

}

//player input to stand/hit...
void player_turn(char key){
    if(key == 'A' || key == 'B' || key == 'C' || key == 'D'){
        player_choice = key;
        if(key == 'A')
            printf("Selected: HIT\n");
        else if(key == 'B')
            printf("Selected: STAND\n");
        else if(key == 'C')
            printf("Selected: DOUBLE\n");
        else if(key == 'D')
            printf("Selected: SPLIT\n");

        printf("Press # to confirm or * to clear\n");
    }
    else if(key == '*'){
        player_choice = '\0';
        printf("Player choice cleared, please reselect\n");
    }
    else if(key == '#'){
        if(player_choice == '\0'){
            printf("Please select a move first.\n");
            return;
        }

        if(player_choice == 'A'){
            hit_move(&player_cards[cards_count_player]);
            cards_count_player++;

            printf("Confirmed: HIT\n");
            compare_cards();

            print_cards();

            if(sum_player_cards > 21){
                if(split && current_hand == 1){
                    second_hand();
                }
                else if(split){
                    game_state = DEALER_TURN;
                }
                else{
                    result = -1;
                    game_state = ROUND_OVER;
                }
                
            }
        }
        else if(player_choice == 'B'){
            play_sound(stand, CALC_LENGTH(stand));
            printf("Confirmed: STAND\n");
            if(split && current_hand == 1){
                    second_hand();
            }
            else{
                game_state = DEALER_TURN;
            }
        }
        else if(player_choice == 'C'){
            if(split || cards_count_player != 2){
                printf("You cannot double down when you have more than 2 cards or after split.\n");
                printf("Press A (HIT), B (STAND), then # to confirm\n");
            }
            else if(balance < bet){
                printf("Not enough balance to play double down\n");
            }
            else{
                balance -=bet;
                bet *=2;
                printf("Confirmed: DOUBLE DOWN. Double down in process, current bet is %d\n", bet);

                hit_move(&player_cards[cards_count_player]);
                cards_count_player++;

                compare_cards();
                print_cards();
                
                if(sum_player_cards > 21){
                    result = -1;
                    game_state = ROUND_OVER;
                }
                else{
                    game_state = DEALER_TURN;
                }

            } 
        }
        else if(player_choice == 'D'){
            int card1 = player_cards[0].num > 10 ? 10: player_cards[0].num;
            int card2 = player_cards[1].num > 10 ? 10: player_cards[1].num;

            if(cards_count_player > 2 || split){
                printf("You cannot split. Split only works once on your first two cards\n");

            }
            else if(card1 != card2){
                printf("You cannot split. Split needs two cards of the same value\n");
            }
            else{
                if(balance < bet){
                    printf("Not enough balance to split\n");
                }
                else{
                    balance -=bet;
                    split = 1;
                    current_hand = 1;
                    split_card = player_cards[1];

                    random_cards(&player_cards[1]);
                    compare_cards();

                    printf("Confirmed: SPLIT, playing first hand\n");
                    print_cards();
                    printf("Press A (HIT) or B (STAND), then # to confirm\n");

                }
                
            }
            
            
        }
        
        player_choice = '\0';

    }

}

void dealer_turn(){
    compare_cards();
    
    while(sum_dealer_cards <= 16){
        hit_move(&dealer_cards[cards_count_dealer]);
        cards_count_dealer++;
        
        compare_cards();
    };

    stand_move();
    game_state = ROUND_OVER;
    return;

}
