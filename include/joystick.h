#ifndef JOYSTICK_H
#define JOYSTICK_H

#include <stdint.h>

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

void joy_init(void);
uint16_t read_axis(int channel);    
int joy_get_direction(void);        
int joy_sw_pressed(void);        

#endif