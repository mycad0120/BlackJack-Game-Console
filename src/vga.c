#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/clocks.h"
#include "vga.pio.h"

#define VGA_PIN_RGB    13   // GP13..GP20
#define VGA_PIN_HSYNC  27
#define VGA_PIN_VSYNC  28

#define VGA_WIDTH   320
#define VGA_HEIGHT  240

// 0-255 red, green, blue -> one byte (3 bits red, 3 green, 2 blue)
#define RGB332(r, g, b) ((uint8_t)(((r) & 0xE0) | (((g) & 0xE0) >> 3) | (((b) & 0xC0) >> 6)))
#define COL_TABLE    RGB332(0, 128, 32)     // same green as make_cards.py
#define COL_BLACK    RGB332(0, 0, 0)
#define COL_WHITE    RGB332(255, 255, 255)
#define COL_YELLOW   RGB332(255, 255, 0)
#define COL_BLUE     RGB332(0, 0, 192)

#define CARD_W     56
#define CARD_H     80
#define CARD_BACK  52     // cards are 0..51 = suit * 13 + rank (clubs, diamonds, hearts, spades)

#define HAND_DEALER  0
#define HAND_PLAYER  1
#define HAND_SPLIT   2    // empty unless the player has split
#define MAX_HAND     11

typedef struct {
    int card[MAX_HAND];   // CARD_BACK = face down
    int count;
} vga_hand_t;

// Everything on screen. The game changes this, then calls vga_show().
typedef struct {
    vga_hand_t hand[3];
    int active_hand;          // which player hand is marked during a split
    int balance;
    int bet;
    const char *message;      // text between the hands, or NULL
    const char *menu[4];      // joystick options along the bottom
    int menu_count;           // 0 = no menu
    int menu_selected;
} vga_table_t;

// CARD IMAGES plug in here. Point this at a function that returns the 56x80 RGB565 pixels
// (the CARDxx.RAW layout) of a card ALREADY IN RAM, or NULL. It is called while drawing,
// so it must not read the SD card. With NULL a plain stand-in card is drawn.
const uint8_t *(*vga_card_pixels)(int card) = NULL;

// Optional function to run once per animation frame, e.g. vga_each_frame = sound_update;
void (*vga_each_frame)(void) = NULL;

#pragma GCC push_options
#pragma GCC optimize ("O2")       // platformio.ini uses -O0, too slow for pixel loops

/* ================= video signal (PIO + DMA) ================= */

#define VGA_LINES        480
#define PIXEL_CLOCK_HZ   25000000
#define WORDS_PER_LINE   (VGA_WIDTH / 4)

// Two framebuffers: one is on screen while we draw into the other (2 x 76,800 bytes)
static uint8_t vga_frames[2][VGA_WIDTH * VGA_HEIGHT] __attribute__((aligned(4)));

// For each vga_frames, the start address of all 480 VGA lines. Every vga_frames row
// appears twice (240 -> 480). The final NULL ends the frame and raises the interrupt.
static const uint8_t *vga_lines[2][VGA_LINES + 1];

static int vga_data_chan;
static int vga_ctrl_chan;
static volatile int vga_front = 0;
static volatile bool vga_swap_pending = false;

// Runs once per frame, at the start of the vertical blank
static void vga_dma_isr(void) {
    if (!dma_channel_get_irq0_status(vga_data_chan)) {
        return;
    }
    dma_channel_acknowledge_irq0(vga_data_chan);

    if (vga_swap_pending) {
        vga_front ^= 1;
        vga_swap_pending = false;
    }
    // Restart at the top of the (possibly new) front buffer
    dma_channel_set_read_addr(vga_ctrl_chan, vga_lines[vga_front], true);
}

static void vga_init_pio(PIO pio, uint sm_h, uint sm_v, uint sm_rgb) {
    uint off_h = pio_add_program(pio, &vga_hsync_program);
    uint off_v = pio_add_program(pio, &vga_vsync_program);
    uint off_rgb = pio_add_program(pio, &vga_rgb_program);

    // HSYNC
    pio_sm_config c = vga_hsync_program_get_default_config(off_h);
    sm_config_set_set_pins(&c, VGA_PIN_HSYNC, 1);
    sm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / PIXEL_CLOCK_HZ);
    pio_gpio_init(pio, VGA_PIN_HSYNC);
    pio_sm_init(pio, sm_h, off_h, &c);
    pio_sm_set_pins_with_mask(pio, sm_h, 1u << VGA_PIN_HSYNC, 1u << VGA_PIN_HSYNC);
    pio_sm_set_consecutive_pindirs(pio, sm_h, VGA_PIN_HSYNC, 1, true);

    // VSYNC
    c = vga_vsync_program_get_default_config(off_v);
    sm_config_set_set_pins(&c, VGA_PIN_VSYNC, 1);
    pio_gpio_init(pio, VGA_PIN_VSYNC);
    pio_sm_init(pio, sm_v, off_v, &c);
    pio_sm_set_pins_with_mask(pio, sm_v, 1u << VGA_PIN_VSYNC, 1u << VGA_PIN_VSYNC);
    pio_sm_set_consecutive_pindirs(pio, sm_v, VGA_PIN_VSYNC, 1, true);

    // RGB
    c = vga_rgb_program_get_default_config(off_rgb);
    sm_config_set_out_pins(&c, VGA_PIN_RGB, 8);
    sm_config_set_out_shift(&c, true, true, 32);    // shift right, autopull every 4 pixels
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    for (uint pin = VGA_PIN_RGB; pin < VGA_PIN_RGB + 8; pin++) {
        pio_gpio_init(pio, pin);
        gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_12MA);
    }
    pio_sm_init(pio, sm_rgb, off_rgb, &c);
    pio_sm_set_consecutive_pindirs(pio, sm_rgb, VGA_PIN_RGB, 8, true);

    // Loop counts used by the PIO programs
    pio_sm_put_blocking(pio, sm_h, 640 + 16 - 1);
    pio_sm_put_blocking(pio, sm_v, VGA_LINES - 1);
    pio_sm_put_blocking(pio, sm_rgb, VGA_WIDTH - 1);
}

static void vga_init_dma(PIO pio, uint sm_rgb) {
    vga_data_chan = dma_claim_unused_channel(true);
    vga_ctrl_chan = dma_claim_unused_channel(true);

    // Data channel: one line of pixels -> PIO, then hands over to the control channel
    dma_channel_config d = dma_channel_get_default_config(vga_data_chan);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
    channel_config_set_read_increment(&d, true);
    channel_config_set_write_increment(&d, false);
    channel_config_set_dreq(&d, pio_get_dreq(pio, sm_rgb, true));
    channel_config_set_chain_to(&d, vga_ctrl_chan);
    channel_config_set_irq_quiet(&d, true);         // interrupt only on the NULL entry
    dma_channel_configure(vga_data_chan, &d, &pio->txf[sm_rgb], NULL, WORDS_PER_LINE, false);

    // Control channel: writes the next line address into the data channel and starts it
    dma_channel_config k = dma_channel_get_default_config(vga_ctrl_chan);
    channel_config_set_transfer_data_size(&k, DMA_SIZE_32);
    channel_config_set_read_increment(&k, true);
    channel_config_set_write_increment(&k, false);
    dma_channel_configure(vga_ctrl_chan, &k, &dma_hw->ch[vga_data_chan].al3_read_addr_trig,
                          vga_lines[0], 1, false);

    dma_channel_set_irq0_enabled(vga_data_chan, true);
    irq_add_shared_handler(DMA_IRQ_0, vga_dma_isr, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
    irq_set_enabled(DMA_IRQ_0, true);
}

void vga_init(void) {
    // The PIO timing is counted in 150 MHz cycles
    hard_assert(clock_get_hz(clk_sys) == 150000000);

    for (int b = 0; b < 2; b++) {
        for (int line = 0; line < VGA_LINES; line++) {
            vga_lines[b][line] = &vga_frames[b][(line / 2) * VGA_WIDTH];
        }
        vga_lines[b][VGA_LINES] = NULL;
    }

    PIO pio = pio0;
    uint sm_h = pio_claim_unused_sm(pio, true);
    uint sm_v = pio_claim_unused_sm(pio, true);
    uint sm_rgb = pio_claim_unused_sm(pio, true);

    vga_init_pio(pio, sm_h, sm_v, sm_rgb);
    vga_init_dma(pio, sm_rgb);

    pio_interrupt_clear(pio, 0);
    pio_interrupt_clear(pio, 1);
    dma_channel_start(vga_ctrl_chan);
    pio_enable_sm_mask_in_sync(pio, (1u << sm_h) | (1u << sm_v) | (1u << sm_rgb));
}

/* ================= drawing ================= */

static const uint8_t font5x7[59][7] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, // '!'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '"'
    {0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A}, // '#'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '$'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '%'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '&'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '''
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '('
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ')'
    {0x00,0x04,0x15,0x0E,0x15,0x04,0x00}, // '*'
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, // '+'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ','
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, // '-'
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, // '.'
    {0x01,0x01,0x02,0x04,0x08,0x10,0x10}, // '/'
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // '0'
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // '1'
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, // '2'
    {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}, // '3'
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // '4'
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // '5'
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // '6'
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // '7'
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // '8'
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // '9'
    {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}, // ':'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ';'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '<'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '='
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08}, // '>'
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, // '?'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '@'
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // 'A'
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // 'B'
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, // 'C'
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}, // 'D'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // 'E'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // 'F'
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, // 'G'
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // 'H'
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, // 'I'
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, // 'J'
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // 'K'
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // 'L'
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, // 'M'
    {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, // 'N'
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // 'O'
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // 'P'
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // 'Q'
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // 'R'
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // 'S'
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // 'T'
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // 'U'
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // 'V'
    {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, // 'W'
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // 'X'
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, // 'Y'
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // 'Z'
};

static uint8_t *vga_buffer(void) {
    return vga_frames[vga_front ^ 1];        // the hidden buffer
}

// Shows what was drawn, at the next vertical blank (so nothing tears)
static void vga_swap(void) {
    __compiler_memory_barrier();
    vga_swap_pending = true;
    while (vga_swap_pending) {
        tight_loop_contents();
    }
    if (vga_each_frame) {
        vga_each_frame();
    }
}

static void vga_pixel(int x, int y, uint8_t color) {
    if (x >= 0 && x < VGA_WIDTH && y >= 0 && y < VGA_HEIGHT) {
        vga_buffer()[y * VGA_WIDTH + x] = color;
    }
}

static void vga_rect(int x, int y, int w, int h, uint8_t color) {
    for (int row = y; row < y + h; row++) {
        for (int column = x; column < x + w; column++) {
            vga_pixel(column, row, color);
        }
    }
}

static int vga_text_width(const char *s, int scale) {
    return (int)strlen(s) * 6 * scale;
}

// Capital letters, digits and punctuation; lower case is converted
static void vga_text(int x, int y, const char *s, uint8_t color, int scale) {
    for (; *s; s++, x += 6 * scale) {
        int c = (*s >= 'a' && *s <= 'z') ? *s - 32 : *s;
        if (c < 32 || c > 90) {
            c = '?';
        }
        for (int row = 0; row < 7; row++) {
            for (int bit = 0; bit < 5; bit++) {
                if (font5x7[c - 32][row] & (0x10 >> bit)) {
                    vga_rect(x + bit * scale, y + row * scale, scale, scale, color);
                }
            }
        }
    }
}

// Draws a card; width < CARD_W squeezes it around its centre (used for the flip)
static void vga_card(int x, int y, int card, int width) {
    const uint8_t *img = vga_card_pixels ? vga_card_pixels(card) : NULL;
    int left = x + (CARD_W - width) / 2;

    if (img) {
        for (int row = 0; row < CARD_H; row++) {
            for (int column = 0; column < width; column++) {
                int i = 2 * (row * CARD_W + column * CARD_W / width);
                uint16_t p = (uint16_t)(img[i] | (img[i + 1] << 8));      // RGB565
                vga_pixel(left + column, y + row,
                          (uint8_t)(((p >> 8) & 0xE0) | ((p >> 6) & 0x1C) | ((p >> 3) & 0x03)));
            }
        }
        return;
    }

    // Stand-in until the real images are connected
    if (width <= 0) {
        return;
    }
    vga_rect(left, y, width, CARD_H, COL_BLACK);
    vga_rect(left + 1, y + 1, width - 2, CARD_H - 2, card == CARD_BACK ? COL_BLUE : COL_WHITE);
    if (card != CARD_BACK && width == CARD_W) {
        static const char *rank[13] = {"A","2","3","4","5","6","7","8","9","10","J","Q","K"};
        static const char *suit[4] = {"C", "D", "H", "S"};
        vga_text(x + 4, y + 4, rank[card % 13], COL_BLACK, 2);
        vga_text(x + 4, y + 22, suit[card / 13], COL_BLACK, 1);
    }
}

/* ================= blackjack screen ================= */

#define DECK_X    256
#define DECK_Y    24
#define FRAMES    18      // length of a deal, in 60ths of a second

// Blackjack value of the face-up cards
int vga_hand_total(const vga_hand_t *h) {
    int total = 0;
    bool ace = false;
    for (int i = 0; i < h->count; i++) {
        if (h->card[i] == CARD_BACK) {
            continue;
        }
        int r = h->card[i] % 13;
        total += (r >= 9) ? 10 : r + 1;
        ace = ace || (r == 0);
    }
    return (ace && total <= 11) ? total + 10 : total;
}

// The strip of screen a hand lives in
static void vga_hand_area(const vga_table_t *t, int hand, int *x, int *w) {
    bool split = t->hand[HAND_SPLIT].count > 0;
    *x = 8;
    *w = (hand == HAND_DEALER) ? DECK_X - 16 : VGA_WIDTH - 16;
    if (hand != HAND_DEALER && split) {
        *x = (hand == HAND_PLAYER) ? 4 : 164;
        *w = 152;
    }
}

// Where card number i of a hand goes; cards overlap more as the hand grows
static void vga_card_spot(const vga_table_t *t, int hand, int i, int *x, int *y) {
    int area_x, area_w;
    vga_hand_area(t, hand, &area_x, &area_w);
    int n = t->hand[hand].count;
    int step = CARD_W + 4;
    if (n > 1 && CARD_W + (n - 1) * step > area_w) {
        step = (area_w - CARD_W) / (n - 1);
    }
    int width = CARD_W + (n > 1 ? (n - 1) * step : 0);
    int start = area_x + (area_w - (2 * CARD_W + 4)) / 2;
    if (start + width > area_x + area_w) {
        start = area_x + area_w - width;
    }
    *x = start + i * step;
    *y = (hand == HAND_DEALER) ? DECK_Y : 138;
}

static void vga_centered(int cx, int y, const char *s, uint8_t color, int scale) {
    vga_text(cx - vga_text_width(s, scale) / 2, y, s, color, scale);
}

// Draws the whole table, leaving out one card (the one being animated); -1 = draw all
static void vga_draw_table(const vga_table_t *t, int skip_hand, int skip_card) {
    char line[24];
    bool split = t->hand[HAND_SPLIT].count > 0;

    memset(vga_buffer(), COL_TABLE, VGA_WIDTH * VGA_HEIGHT);

    snprintf(line, sizeof(line), "BALANCE: %d", t->balance);
    vga_text(6, 3, line, COL_WHITE, 1);
    snprintf(line, sizeof(line), "BET: %d", t->bet);
    vga_text(VGA_WIDTH - vga_text_width(line, 1) - 6, 3, line, COL_YELLOW, 1);
    vga_card(DECK_X, DECK_Y, CARD_BACK, CARD_W);

    for (int h = 0; h < 3; h++) {
        if (h == HAND_SPLIT && !split) {
            continue;
        }
        vga_hand_t shown = t->hand[h];
        if (h == skip_hand) {
            shown.card[skip_card] = CARD_BACK;      // not counted until it lands
        }
        const char *name = (h == HAND_DEALER) ? "DEALER" :
                           !split ? "PLAYER" : (h == HAND_PLAYER) ? "HAND 1" : "HAND 2";
        bool active = split && h == t->active_hand;
        int total = vga_hand_total(&shown);
        if (total > 0) {
            snprintf(line, sizeof(line), "%s%s %d", active ? ">" : "", name, total);
        } else {
            snprintf(line, sizeof(line), "%s%s", active ? ">" : "", name);
        }
        int area_x, area_w;
        vga_hand_area(t, h, &area_x, &area_w);
        vga_centered(area_x + area_w / 2, h == HAND_DEALER ? 14 : 127, line,
                     active ? COL_YELLOW : COL_WHITE, 1);

        for (int i = 0; i < t->hand[h].count; i++) {
            if (h != skip_hand || i != skip_card) {
                int x, y;
                vga_card_spot(t, h, i, &x, &y);
                vga_card(x, y, t->hand[h].card[i], CARD_W);
            }
        }
    }

    if (t->message) {
        vga_centered(VGA_WIDTH / 2, 108, t->message, COL_YELLOW, 2);
    }

    for (int i = 0; i < t->menu_count; i++) {
        int w = VGA_WIDTH / t->menu_count;
        bool selected = (i == t->menu_selected);
        vga_rect(i * w + 3, 223, w - 6, 15, selected ? COL_YELLOW : COL_BLACK);
        vga_centered(i * w + w / 2, 227, t->menu[i], selected ? COL_BLACK : COL_WHITE, 1);
    }
}

void vga_show(const vga_table_t *t) {
    vga_draw_table(t, -1, -1);
    vga_swap();
}

// Turns card i of a hand over into 'card' (use it for the dealer's hidden card)
void vga_flip_card(vga_table_t *t, int hand, int i, int card) {
    int x, y;
    vga_card_spot(t, hand, i, &x, &y);
    for (int f = -7; f <= 8; f++) {
        vga_draw_table(t, hand, i);
        vga_card(x, y, f < 0 ? t->hand[hand].card[i] : card, CARD_W * (f < 0 ? -f : f) / 8);
        vga_swap();
    }
    t->hand[hand].card[i] = card;
    vga_show(t);
}

// Adds a card to a hand and slides it over from the deck
void vga_deal_card(vga_table_t *t, int hand, int card, bool face_up) {
    if (t->hand[hand].count >= MAX_HAND) {
        return;
    }
    int i = t->hand[hand].count++;
    t->hand[hand].card[i] = CARD_BACK;

    int tx, ty;
    vga_card_spot(t, hand, i, &tx, &ty);
    for (int f = 1; f <= FRAMES; f++) {
        int ease = FRAMES * FRAMES - (FRAMES - f) * (FRAMES - f);     // slows down at the end
        vga_draw_table(t, hand, i);
        vga_card(DECK_X + (tx - DECK_X) * ease / (FRAMES * FRAMES),
                 DECK_Y + (ty - DECK_Y) * ease / (FRAMES * FRAMES), CARD_BACK, CARD_W);
        vga_swap();
    }
    if (face_up) {
        vga_flip_card(t, hand, i, card);
    } else {
        vga_show(t);
    }
}

/* ================= wiring test (delete when no longer needed) ================= */

void vga_test(void) {
    // 8 colour bars for 5 seconds
    for (int i = 0; i < 8; i++) {
        vga_rect(i * 40, 0, 40, VGA_HEIGHT,
                 RGB332((i & 4) ? 255 : 0, (i & 2) ? 255 : 0, (i & 1) ? 255 : 0));
    }
    vga_swap();
    sleep_ms(5000);

    vga_table_t t = {0};
    t.balance = 15;
    t.bet = 5;
    vga_deal_card(&t, HAND_PLAYER, 33, true);     // 8 of hearts
    vga_deal_card(&t, HAND_DEALER, 48, true);     // 10 of spades
    vga_deal_card(&t, HAND_PLAYER, 7, true);      // 8 of clubs
    vga_deal_card(&t, HAND_DEALER, CARD_BACK, false);
    t.menu[0] = "HIT";
    t.menu[1] = "STAND";
    t.menu[2] = "DOUBLE";
    t.menu[3] = "SPLIT";
    t.menu_count = 4;
    vga_show(&t);
    sleep_ms(3000);
    vga_flip_card(&t, HAND_DEALER, 1, 19);        // 7 of diamonds
    sleep_ms(5000);
}

#pragma GCC pop_options