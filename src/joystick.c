#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"

// Select button, active low
#define PIN_JOY_SW 39
// ADC channel 0
#define PIN_JOY_X 40
#define ADC_JOY_X 0
// ADC channel 1
#define PIN_JOY_Y 41
#define ADC_JOY_Y 1

// Directions the joystick can report
#define DIR_NONE 0
#define DIR_LEFT 1
#define DIR_RIGHT 2
#define DIR_UP 3
#define DIR_DOWN 4

// Reading below this = stick pushed LEFT (X) or UP (Y)
#define LOW_LIMIT 1000
// Reading above this = stick pushed RIGHT (X) or DOWN (Y)
#define HIGH_LIMIT 3000 

// The stick counts as released only when BOTH axes read between 1500 and 2500 (back near the centre)
#define RELEASE_LOW 1500
#define RELEASE_HIGH 2500

// Remembers the previous direction so one push is reported only once
int last_dir = DIR_NONE;
// Remembers if the button was pressed on the previous check
int last_pressed = 0;

void joy_init() {
    adc_init();
    adc_gpio_init(PIN_JOY_X);
    adc_gpio_init(PIN_JOY_Y);

    gpio_init(PIN_JOY_SW);
    gpio_pull_up(PIN_JOY_SW);
}

// Read one axis. Returns 0 to 4095
uint16_t read_axis(int channel) {
    adc_select_input(channel);
    return adc_read();
}

// Returns a direction only when the stick is first pushed, otherwise returns DIR_NONE.
int joy_get_direction() {
    uint16_t x = read_axis(ADC_JOY_X);
    uint16_t y = read_axis(ADC_JOY_Y);

    // Waiting for the stick to be released before accepting a new push
    if (last_dir != DIR_NONE) {
        if ((x > RELEASE_LOW) && (x < RELEASE_HIGH) &&
            (y > RELEASE_LOW) && (y < RELEASE_HIGH)) {
            last_dir = DIR_NONE;
        }

        return DIR_NONE;
    }

    // The stick is at rest, so check for a new push.
    int dir = DIR_NONE;

    if (x < LOW_LIMIT) {
        dir = DIR_LEFT;
    }

    else if (x > HIGH_LIMIT) {
        dir = DIR_RIGHT;
    }

    else if (y < LOW_LIMIT) {
        dir = DIR_UP;
    }

    else if (y > HIGH_LIMIT) {
        dir = DIR_DOWN;
    }

    // Save the new push in last_dir and report it once
    if (dir != DIR_NONE) {
        last_dir = dir;
        return dir;
    }

    return DIR_NONE;
}

// Returns 1 only once per press (when the button goes from released to pressed), 0 otherwise
int joy_sw_pressed() {
    int pressed = 0;
    int result = 0;

    if (gpio_get(PIN_JOY_SW) == 0) {
        pressed = 1;
    }

    // A new press happens only when the button is down now and was up on the last check
    if ((pressed == 1) && (last_pressed == 0)) {
        result = 1;
    }

    last_pressed = pressed;
    return result;
}