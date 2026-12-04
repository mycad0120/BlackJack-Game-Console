#pragma once
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "pwm.h"

#define AUDIO_PIN 3
const sound blackjack[] = {{523,100},{659,100},{784,100},{1047,100},{784,100},{1047,300}};
const sound round_win[] =  {{523,100},{659,100},{784,100},{1047,250}};
const sound round_lose[] = {{392,150},{330,150},{262,350}};
const sound game_win[] = {{523,150},{659,150},{784,150},{1047,150},{0,50},{784,100},{1047,500}};
const sound game_lose[] = {{392,250},{370,250},{349,250},{330,600}};

const sound hit[] = {{880, 50}, {1175,70}}; 
const sound stand[] = {{659, 100}, {784,150}};
const sound push[] = {{392,120},{0,40},{392,200}};
const sound deal[] = {{1200,30}};

uint slice;
uint chan;
void set_pwm_properties(uint16_t freq){
    if(!freq){
        pwm_set_chan_level(slice, chan, 0);
        return;
    }

    uint32_t wrap = (clock_get_hz(clk_sys)/16) / freq - 1;
    pwm_set_wrap(slice, wrap);
    //50% duty cycle
    pwm_set_chan_level(slice, chan, wrap/2);
}

void setup_pin(){
    printf("PWM step 1\n");
    gpio_set_function(AUDIO_PIN, GPIO_FUNC_PWM);
    slice = pwm_gpio_to_slice_num(AUDIO_PIN);
    chan = pwm_gpio_to_channel(AUDIO_PIN);
    pwm_set_clkdiv(slice,16.0);
    pwm_set_enabled(slice, true);
    set_pwm_properties(0);
}

const sound *current = NULL;
uint8_t idx = 0;
uint8_t current_len = 0;
absolute_time_t end_time;

void play_sound(const sound *notes, uint8_t len){
    if(!notes || len == 0){
        return;
    }
    
    current = notes;
    current_len = len;

    idx = 0;
    pwm_set_enabled(slice, true);
    set_pwm_properties(current[0].freq);
    end_time = make_timeout_time_ms(current[0].time);
}

void sound_update(){
    if(!current || !time_reached(end_time)){
        return;
    }
    idx++;

    if(idx >= current_len){
        current = NULL;
        current_len = 0;
        
        pwm_set_chan_level(slice, chan, 0);
        pwm_set_enabled(slice, false); 
        return;
    }
    else{
        set_pwm_properties(current[idx].freq);
        end_time = make_timeout_time_ms(current[idx].time);
    }
}
