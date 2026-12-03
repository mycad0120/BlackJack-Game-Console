#ifndef PWM_H
#define PWM_H

#include <stdint.h>

#define CALC_LENGTH(arr) (sizeof(arr) / sizeof(arr[0]))

typedef struct {
    uint16_t freq;
    uint16_t time;
} sound;

// Sound sequence declarations
extern const sound blackjack[6];
extern const sound round_win[4];
extern const sound round_lose[3];
extern const sound game_win[7];
extern const sound game_lose[4];

extern const sound hit[2];
extern const sound stand[2];
extern const sound push[3];
extern const sound deal[1];

// Function declarations
void set_pwm_properties(uint16_t freq);
void setup_pin(void);
void play_sound(const sound *notes, uint8_t len);
void sound_update(void);

#endif
