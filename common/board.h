/*
 * What both programs need from the board: a serial port for messages, and two
 * LEDs. Green (LD4) means the app runs. Red (LD5) means the bootloader stopped.
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>

void board_init(void);

void print(const char *text);
void print_number(uint32_t number);
void print_wait_until_sent(void);

void green_led_toggle(void);
void red_led_on(void);

#endif
