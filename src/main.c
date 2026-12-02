#include <stdio.h>
#include "keypad.c"
#include "joystick.c"
#include "pwm.c"

// When testing joystick
#define JOYSTICK
// When testing keypad
#define KEYPAD_TEST

int main() {
    stdio_init_all();
    sleep_ms(2000);

    #ifdef JOYSTICK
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
