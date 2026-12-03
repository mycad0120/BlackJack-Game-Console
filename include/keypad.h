#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>

void keypad_init_pins(void);
void keypad_init_timer(void);
uint32_t key_pop(void);

#endif
