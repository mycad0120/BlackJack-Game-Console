#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "keypad.h"
#include "joystick.h"
#include "pwm.h"
#include "sdcard.h"
#include "game.h"
#include "hardware/timer.h"
#include "hardware/irq.h"

// in vga.c
void vga_init(void);
void game_screen_update(void);
// in menu.c
void menu_run(bool in_game);
void menu_round_finished(void);
// in game.c
extern int bet;
extern char player_choice;


uint8_t buf[CARD_BYTES];

extern char font[];

static struct repeating_timer sound_timer;

static bool sound_timer_cb(struct repeating_timer *t){
    sound_update();
    return true;
}
// When testing joystick
//#define JOYSTICK_TEST
// When testing keypad
//#define KEYPAD_TEST
// When testing SD card
//#define SD_TEST
// When testing game
#define GAME_TEST

int main() {
    stdio_init_all();
    vga_init();
    sleep_ms(100);                      // short, so the menu appears right away
    keypad_init_pins();
    keypad_init_timer();
    setup_pin();
    add_repeating_timer_ms(5, sound_timer_cb, NULL, &sound_timer);

    #ifdef JOYSTICK_TEST
    joy_init();

    for(;;) {
        // Display joystick X and Y values to check the movement limits
        printf("X = %4d, Y = %4d\n", read_axis(ADC_JOY_X), read_axis(ADC_JOY_Y));

        // Direction prints only once per push
        int dir = joy_get_direction();

        if (dir == DIR_LEFT) {
            printf("LEFT\n");
        }

        if (dir == DIR_RIGHT) {
            printf("RIGHT\n");
        }

        if (dir == DIR_UP) {
            printf("UP\n");
        }

        if (dir == DIR_DOWN) {
            printf("DOWN\n");
        }

        // Button prints only once per press
        if (joy_sw_pressed()) {
            printf("BUTTON PRESSED\n");
        }

        sleep_ms(50);
    }
    #endif

    #ifdef KEYPAD_TEST
    for (;;) {
        uint32_t keyevent = key_pop();
        char c = (char)(keyevent & 0xFF);
        if (keyevent & (1 << 8))
            if(c == 'A')
                printf("Pressed: HIT\n");
            else if(c == 'B')
                printf("Pressed: STAND\n");
            else if(c == 'C')
                printf("Pressed: DOUBLE\n");
            else if(c == 'D')
                printf("Pressed: SPLIT\n");
            else if(c == '*')
                printf("Pressed: CLEAR\n");
            else if(c == '#')
                printf("Pressed: ENTER\n");
            else 
                printf("Pressed: %c\n", c);
            
        else if (keyevent != 0)
            printf("Released: %c\n", c);
    }
    #endif

    #ifdef SD_TEST
    int count = 0;
    for(;;) {        
        printf("\n--- Test run %d ---\n", count);
        printf("1. Mount: %d (%s)\n", sd_mount(), sd_status);
        
        printf("2. Load CARD00.RAW: %d (%s)\n", sd_load_card(0, buf), sd_status);
        printf("   Load CARD52.RAW: %d (%s)\n", sd_load_card(52, buf), sd_status);

        printf("3. Save 77 points, round %d: %d (%s)\n", count, sd_save_points(77, count), sd_status);

        int p = 0, r = 0;
        printf("4. Load save: %d (%s)\n", sd_load_points(&p, &r), sd_status);
        printf("   points = %d, round = %d (expect 77 and %d)\n", p, r, count);

        printf("5. Delete save: %d (%s)\n", sd_delete_save(), sd_status);
        printf("Done.\n");
        count++;

        sleep_ms(2000);
    }
    #endif

    #ifdef GAME_TEST
    menu_run(false);                    // start menu: new game or resume

    while (true) {
        game_screen_update();

        switch (game_state) {
            case MAKE_BET:
            case PLAYER_TURN: {
                uint32_t keyevent = key_pop();

                if (keyevent & (1 << 8)) {
                    char key = (char)(keyevent & 0xFF);

                    // * with nothing typed or selected opens the menu
                    bool nothing_entered = (game_state == MAKE_BET) ? (bet == 0)
                                                                    : (player_choice == '\0');
                    if (key == '*' && nothing_entered) {
                        menu_run(true);
                    } else if (game_state == MAKE_BET) {
                        betting(key);
                    } else {
                        player_turn(key);
                    }
                }
                break;
            }
            case DEALER_TURN:
                dealer_turn();
                break;

            case ROUND_OVER:
                end_round();
                menu_round_finished();     // progress that SAVE GAME keeps
                break;

            case GAME_OVER: {
                end_game();
                uint32_t keyevent;
                do {                            // wait for #
                    keyevent = key_pop();
                } while (!(keyevent & (1 << 8)) || (char)(keyevent & 0xFF) != '#');
                menu_run(false);                // start another game
                break;
            }
        }
    }

    #endif
    return 0;
}