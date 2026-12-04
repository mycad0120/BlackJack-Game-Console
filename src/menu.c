// Start menu, in-game menu, and saving / resuming a game on the SD card
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "keypad.h"
#include "game.h"
#include "sdcard.h"
#include "joystick.h"

#define START_BALANCE  20     // same as INITIAL_BALANCE in game.c

// in vga.c
void vga_menu_screen(const char *const items[], int count, int selected,
                     const char *info, const char *message, bool can_go_back);
void game_screen_reset(void);

// in keypad.c
bool key_waiting(void);

// in game.c
extern int balance, bet, split, current_hand, split_sum, result, game_result;
extern int cards_count, cards_count_player, cards_count_dealer;
extern char player_choice;

// Progress as of the last FINISHED round. This is all that gets saved.
static int last_balance = START_BALANCE;
static int rounds_played = 0;

// Call right after end_round()
void menu_round_finished(void) {
    last_balance = balance;
    rounds_played++;
}

// Reads the save file. Returns true if there is a usable saved game.
static bool read_save(int *points, int *rounds) {
    return sd_mount() && sd_load_points(points, rounds) &&
           *points >= 5 && *points < 100 && *rounds >= 0;
}

static void clear_round(void) {
    bet = 0;
    split = 0;
    current_hand = 1;
    split_sum = 0;
    result = 0;
    game_result = 0;
    player_choice = '\0';
    cards_count = 0;
    cards_count_player = 0;
    cards_count_dealer = 0;
    game_screen_reset();
}

static void new_game(void) {
    if (sd_mount()) {
        sd_delete_save();               // a new game replaces the saved one
    }
    clear_round();
    last_balance = START_BALANCE;
    rounds_played = 0;
    init_game();
}

// Continues from the saved balance, at the start of a fresh round
static bool resume_game(void) {
    int points, rounds;
    if (!read_save(&points, &rounds)) {
        return false;
    }
    clear_round();
    balance = points;
    last_balance = points;
    rounds_played = rounds;
    game_state = MAKE_BET;
    srand(time_us_32());                // so the next cards are not predictable
    printf("Saved game resumed. Balance: %d, rounds played: %d\n", balance, rounds_played);
    return true;
}

// Sets up the joystick the first time the menu is shown
static void joystick_start(void) {
    static bool ready = false;
    if (!ready) {
        joy_init();
        sleep_ms(10);                   // let the button's pull-up settle
        joy_sw_pressed();
        ready = true;
    }
}

// Shows the menu and returns when there is a game to play.
// in_game: true if opened during a game (adds SAVE and BACK)
void menu_run(bool in_game) {
    int saved_points = 0, saved_rounds = 0;
    const char *message = NULL;
    char info[48];

    vga_menu_screen(NULL, 0, -1, NULL, "CHECKING SD CARD", false);
    bool has_save = read_save(&saved_points, &saved_rounds);
    joystick_start();

    // the highlighted option, '1' to '4'. Start on one that can't lose anything
    char selected = in_game ? '4' : (has_save ? '2' : '1');

    while (true) {
        // build the list: RESUME only appears when there is a saved game
        const char *items[4];
        char numbers[4];
        int count = 0;
        items[count] = "1 NEW GAME";
        numbers[count++] = '1';
        if (has_save) {
            items[count] = "2 RESUME SAVED GAME";
            numbers[count++] = '2';
        }
        if (in_game) {
            items[count] = "3 SAVE GAME";
            numbers[count++] = '3';
            items[count] = "4 BACK TO GAME";
            numbers[count++] = '4';
        }

        int highlighted = 0;
        for (int i = 0; i < count; i++) {
            if (numbers[i] == selected) {
                highlighted = i;
            }
        }
        if (has_save) {
            snprintf(info, sizeof info, "SAVED: BALANCE %d, ROUNDS PLAYED %d",
                     saved_points, saved_rounds);
        }
        const char *shown = message;
        if (selected == '1' && has_save) {
            shown = "ERASES THE SAVE";
        }
        vga_menu_screen(items, count, highlighted, has_save ? info : NULL, shown, in_game);

        // wait for the joystick or the keypad
        char key = 0;
        int move = 0;
        bool pressed = false;
        while (!key && !move && !pressed) {
            if (key_waiting()) {
                uint32_t keyevent = key_pop();
                if (keyevent & (1 << 8)) {          // ignore key releases
                    key = (char)(keyevent & 0xFF);
                }
            }
            int direction = joy_get_direction();
            if (direction == DIR_UP) {
                move = -1;
            } else if (direction == DIR_DOWN) {
                move = 1;
            }
            pressed = joy_sw_pressed();
            sleep_ms(20);
        }

        bool listed = false;
        for (int i = 0; i < count; i++) {
            listed = listed || (numbers[i] == key);
        }

        if (move) {                                 // wraps around top and bottom
            selected = numbers[(highlighted + move + count) % count];
            message = NULL;
        } else if (listed) {
            selected = key;
            message = NULL;
        } else if (key == '*' && in_game) {
            return;
        } else if (key == '#' || pressed) {
            if (selected == '1') {
                new_game();
                return;
            } else if (selected == '2') {
                if (resume_game()) {
                    return;
                }
                has_save = false;
                message = "CANNOT READ SAVE";
                selected = '1';
            } else if (selected == '3') {
                if (sd_mount() && sd_save_points(last_balance, rounds_played)) {
                    message = "GAME SAVED";
                    has_save = true;
                    saved_points = last_balance;
                    saved_rounds = rounds_played;
                    selected = '4';                 // next press goes back to the game
                } else {
                    message = "SAVE FAILED";
                    has_save = read_save(&saved_points, &saved_rounds);
                }
                printf("%s (%s)\n", message, sd_status);
            } else if (selected == '4') {
                return;
            }
        }
    }
}