#include "pico/stdlib.h"
#include <hardware/gpio.h>
#include <stdio.h>
#include "queue.h"
#include "hardware/irq.h"
#include "hardware/structs/timer.h"
#include "hardware/structs/sio.h"
#include "keypad.h"

// Global column variable
int col = -1;

// Global key state
static bool state[16]; // Are keys pressed/released

// Keymap for the keypad
const char keymap[17] = "DCBA#9630852*741";
char key = '\0';
// Defined here to avoid circular dependency issues with autotest
// You can see the struct definition in queue.h
KeyEvents kev = { 
    .head = 0, 
    .tail = 0 
};

/********************************************************* */
// Implement the functions below.

void keypad_init_pins() {
    //gpio_init();
    //initialize input
    //  rows input 5-8
    for(int i=5; i<9;i++){
        gpio_set_dir(i, 0);
        gpio_set_function(i, 5);
        gpio_pull_down(i);
    }
    //columns output 9-12
    for(int i=9; i<13;i++){
        gpio_set_dir(i, 1);
        gpio_set_function(i, 5);
    }

}

void keypad_drive_column() {
    //acknowledge but how to determine timer 0 or 1
    hw_clear_bits(&timer_hw->intr, 1u << 0);
    
    if(col==3){
        col=0;
    }
    else{
        col++;
    }
    //toggle the column?
    //sio_hw->gpio_togl = (sio_hw->gpio_out & (0x000003C0)) ^ (1 << (col+6));
    //1 from 6 to 9 pin and xor with 1<< col+6

    sio_hw->gpio_clr = 0x00001E00;
    sio_hw->gpio_set = (1u<< (col+9));
    
    uint64_t target25 = timer_hw->timerawl + 1000;
    
    timer_hw->alarm[0] = (uint32_t) target25;
    
    
    //gpio_init()
    
}

uint8_t keypad_read_rows() {
    //row 1- pin 5 row 2 pin 6....
    return(gpio_get(5)*1 +gpio_get(6)*2 +gpio_get(7)*4 +gpio_get(8) *8) ;
    
}



void keypad_isr() {
    // fill in
    //change alarm 1 on timer 0 but how does it know it's timer 0
    hw_clear_bits(&timer_hw->intr, 1u << 1);
    uint8_t row= keypad_read_rows();
        
    for(int i=5; i<9;i++){
        
        key = keymap[(8-i)+4*col];

        if(row & (1<<(8-i))){
            if(!state[(8-i)+4*col]){
                state[(8-i)+4*col] = 1;
                //keypressed
                key_push((1<<8) |key);
            }
        }
        
        else{
            if(state[(8-i)+4*col]){
                state[(8-i)+4*col]=0;
                key_push(key);

            }
        }
        
        
    }
    uint64_t target25 = timer_hw->timerawl + 25000;
    
    timer_hw->alarm[1] = (uint32_t) target25;
    

    
}

void keypad_init_timer() {
    //enabling interrupt for alarm 0

    hw_set_bits(&timer_hw->inte, 1u << 0);
    // when timer - alarm 0 happens go to keypad_drive_column
    irq_set_exclusive_handler(TIMER0_IRQ_0, keypad_drive_column);
    //irq_set_enabled(); set cpu to allow interrupt
    nvic_hw->iser[TIMER0_IRQ_0/32] = 1<<TIMER0_IRQ_0;
    //define delay time

    uint64_t target0 = timer_hw->timerawl + 1000000;
    timer_hw->alarm[0] = (uint32_t) target0;

    hw_set_bits(&timer_hw->inte, 1u << 1);
    // Set irq handler for alarm irq
    irq_set_exclusive_handler(TIMER0_IRQ_1, keypad_isr);
    //irq_set_enabled(); set cpu to allow interrupt
    nvic_hw->iser[TIMER0_IRQ_1/32] = 1<<TIMER0_IRQ_1;
    uint64_t target1 = timer_hw->timerawl + 1010000;
    timer_hw->alarm[1] = (uint32_t) target1;

}

bool key_waiting(void) {
    return kev.head != kev.tail;
}