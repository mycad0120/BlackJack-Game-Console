#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/timer.h"
#include "hardware/irq.h"

void keypad_init_pins();
void keypad_init_timer();
void display_init_pins();
void display_init_timer();
void display_print(const uint16_t message[]);
uint32_t key_pop();
//void autotest();
//void game();

extern char font[]; // Font mapping for 7-segment display


#define KEYPAD_TEST
int main()
{
    // Configures our microcontroller to 
    // communicate over UART through the TX/RX pins
    stdio_init_all();

    // Uncomment when you need to run autotest.
    // Keep this commented out until you need it
    // since it adds a lot of time to the upload process.

    #ifdef KEYPAD_TEST
    keypad_init_pins();
    keypad_init_timer();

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
    for(;;);
    return 0;
}
