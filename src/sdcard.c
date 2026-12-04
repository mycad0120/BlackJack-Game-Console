#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "ff.h"
#include "sdcard.h"

// Holds the SD card file system
FATFS fs_storage;

// Last SD card action
char sd_status[64] = "";

void init_spi_sdcard() {
    // Configure SCK, MOSI, MISO as SPI pins
    gpio_set_function(PIN_SD_MISO, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SD_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SD_MOSI, GPIO_FUNC_SPI);

    // Configure CS as a regular GPIO pin controlled by SIO
    gpio_init(PIN_SD_CS);
    gpio_set_dir(PIN_SD_CS, GPIO_OUT);
    // Set CS to be high (inactive)
    gpio_put(PIN_SD_CS, 1);

    // 400 KHz baudrate, 8-bit data size, CPOL = 0 and CPHA = 0
    spi_init(spi0, 400 * 1000);
    spi_set_format(spi0, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
}

void disable_sdcard() {
    // Set CS high (inactive)
    gpio_put(PIN_SD_CS, 1);

    // Send 0xFF over SPI to give the SD card some clock cycles to finish up
    uint8_t ff = 0xFF;
    spi_write_blocking(spi0, &ff, 1);

    // Make the MOSI pin a GPIO pin and force it high (release the MOSI line)
    gpio_set_function(PIN_SD_MOSI, GPIO_FUNC_SIO);
    gpio_set_dir(PIN_SD_MOSI, GPIO_OUT);
    gpio_put(PIN_SD_MOSI, 1);
}

void enable_sdcard() {
    // Make the MOSI pin an SPI pin again
    gpio_set_function(PIN_SD_MOSI, GPIO_FUNC_SPI);

    // Set CS low (active)
    gpio_put(PIN_SD_CS, 0);
}

void sdcard_io_high_speed() {
    // Change the baudrate of the SPI peripheral to 12 MHz
    spi_init(spi0, 12 * 1000 * 1000);
    spi_set_format(spi0, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
}

void init_sdcard_io() {
    init_spi_sdcard();
    disable_sdcard();
}

// FatFs calls this to date-stamp files. Fixed date: 2026-12-02 00:00:00
DWORD get_fattime() {
    return ((DWORD)(2026 - 1980) << 25) | ((DWORD)12 << 21) | ((DWORD)2 << 16);
}

// Mounts the SD card. Returns 1 if it worked, 0 if it failed.
int sd_mount() {
    init_sdcard_io();

    FRESULT fr = f_mount(&fs_storage, "", 1);
    if (fr != FR_OK) {
        snprintf(sd_status, sizeof sd_status, "SD ERROR: MOUNT FAILED (%d)", (int)fr);
        return 0;
    }

    snprintf(sd_status, sizeof sd_status, "SD CARD MOUNTED");
    return 1;
}

// Loads one card image into buf. Returns 1 if it worked, 0 if it failed.
// Card files are CARDS/CARD00.RAW to CARDS/CARD52.RAW.
int sd_load_card(int num, uint8_t *buf) {
    char name[32];
    FIL fil;
    UINT bytes_read;

    if ((num < 0) || (num > CARD_BACK)) {
        return 0;
    }

    snprintf(name, sizeof name, "cards/CARD%02d.RAW", num);

    FRESULT fr = f_open(&fil, name, FA_READ);
    if (fr != FR_OK) {
        snprintf(sd_status, sizeof sd_status, "SD ERROR: CANNOT OPEN %s (%d)", name, (int)fr);
        return 0;
    }

    fr = f_read(&fil, buf, CARD_BYTES, &bytes_read);
    f_close(&fil);

    if (fr != FR_OK) {
        snprintf(sd_status, sizeof sd_status, "SD ERROR: READ %s (%d)", name, (int)fr);
        return 0;
    }

    // The file must contain 1 full card image
    if (bytes_read != CARD_BYTES) {
        snprintf(sd_status, sizeof sd_status, "SD ERROR: %s IS %u BYTES", name, (unsigned)bytes_read);
        return 0;
    }

    snprintf(sd_status, sizeof sd_status, "SD READ %s %u BYTES", name, (unsigned)bytes_read);
    return 1;
}

// Saves the points and round number to SAVE.TXT. Returns 1 if it worked.
int sd_save_points(int points, int round) {
    FIL fil;

    // Create the file, or replace it if it already exists
    FRESULT fr = f_open(&fil, "SAVE.TXT", FA_WRITE | FA_CREATE_ALWAYS);
    if (fr != FR_OK) {
        snprintf(sd_status, sizeof sd_status, "SD ERROR: CANNOT SAVE (%d)", (int)fr);
        return 0;
    }

    int written = f_printf(&fil, "%d %d\n", points, round);

    // Closing the file also writes the data to the card
    fr = f_close(&fil);

    if (written < 0) {
        snprintf(sd_status, sizeof sd_status, "SD ERROR: SAVE WRITE");
        return 0;
    }

    if (fr != FR_OK) {
        snprintf(sd_status, sizeof sd_status, "SD ERROR: SAVE CLOSE (%d)", (int)fr);
        return 0;
    }

    snprintf(sd_status, sizeof sd_status, "SD WROTE SAVE.TXT: %d POINTS, ROUND %d", points, round);
    return 1;
}

// Reads the points and round number from SAVE.TXT. Returns 1 if it worked.
int sd_load_points(int *points, int *round) {
    FIL fil;
    char line[32];

    FRESULT fr = f_open(&fil, "SAVE.TXT", FA_READ);
    if (fr != FR_OK) {
        snprintf(sd_status, sizeof sd_status, "SD: NO SAVE FILE, NEW GAME");
        return 0;
    }

    char *got = f_gets(line, sizeof line, &fil);
    f_close(&fil);

    if (got == NULL) {
        return 0;
    }

    if (sscanf(line, "%d %d", points, round) != 2) {
        return 0;
    }

    snprintf(sd_status, sizeof sd_status, "SD READ SAVE.TXT: %d POINTS, ROUND %d", *points, *round);
    return 1;
}

// Deletes SAVE.TXT (used when a new game starts)
int sd_delete_save() {
    FRESULT fr = f_unlink("SAVE.TXT");
    snprintf(sd_status, sizeof sd_status, "SD: SAVE FILE DELETED");
    return (fr == FR_OK);
}