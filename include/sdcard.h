#ifndef SDCARD_H
#define SDCARD_H
#include <stdint.h>

// SPI0
#define PIN_SD_MISO 36
#define PIN_SD_CS 33
#define PIN_SD_SCK 34
#define PIN_SD_MOSI 35

// Card images: 56 x 80 pixels, 2 bytes per pixel (RGB565)
// Cards 0 to 51 are the cards, 52 is the card back
#define CARD_BACK   52      
#define CARD_BYTES  8960

// Text describing the last SD card action
extern char sd_status[];

void init_spi_sdcard();
void disable_sdcard();
void enable_sdcard();
void sdcard_io_high_speed();
void init_sdcard_io();

int sd_mount();
int sd_load_card(int num, uint8_t *buf);
int sd_save_points(int points, int round);
int sd_load_points(int *points, int *round);
int sd_delete_save();
void sd_list(const char *path);  
#endif