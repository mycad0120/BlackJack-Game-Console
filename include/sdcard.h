#ifndef SDCARD_H
#define SDCARD_H

#include <stdint.h>

// SPI0 pins
#define PIN_SD_MISO 36
#define PIN_SD_CS   33
#define PIN_SD_SCK  34
#define PIN_SD_MOSI 35

#define CARD_BACK  52       // CARDS/CARD52.RAW is the card back
#define CARD_BYTES 8960     // 56 x 80 pixels x 2 bytes (RGB565)

extern char sd_status[];    // last SD card action

int sd_mount();
int sd_load_card(int num, uint8_t *buf);
int sd_save_points(int points, int round);
int sd_load_points(int *points, int *round);
int sd_delete_save();
#endif