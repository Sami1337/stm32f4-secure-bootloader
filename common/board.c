#include "board.h"
#include "stm32f407.h"

/*
 * Pins of the STM32F407G-DISC1 board (UM1472, sections 7.3.3 and 7.5):
 *   PA2   USART2 transmit, connector P1 pin 14
 *   PD12  green LED LD4
 *   PD14  red LED LD5
 */

/* Values of the 2 bit fields in GPIOx_MODER (RM0090 8.4.1). */
#define PIN_IS_OUTPUT       1u
#define PIN_IS_ALTERNATE    2u

/* On PA2, alternate function 7 is USART2_TX (datasheet DS8626, table 9). */
#define AF7_USART2          7u

/*
 * 115200 baud. After reset the chip runs from its internal 16 MHz clock, and we
 * keep that clock. RM0090 30.3.4 says: baud = clock / (16 * USARTDIV). BRR holds
 * USARTDIV * 16, so BRR = clock / baud = 16000000 / 115200 = 138.9, which rounds
 * to 139. The real speed is 16000000 / 139 = 115108 baud, an error of 0.08 %.
 */
#define BRR_115200_BAUD     139u

void board_init(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIODEN;
    RCC_APB1ENR |= RCC_APB1ENR_USART2EN;
    /* A clock needs a moment to start (errata ES0182, 2.2.13). A read is enough. */
    (void)RCC_AHB1ENR;
    (void)RCC_APB1ENR;

    /* PA2 belongs to USART2. Change only the bits of this pin, keep the others. */
    GPIOA_AFRL = (GPIOA_AFRL & ~(0xFu << GPIO_AFRL_AFRL2_Pos))
               | (AF7_USART2 << GPIO_AFRL_AFRL2_Pos);
    GPIOA_MODER = (GPIOA_MODER & ~(3u << GPIO_MODER_MODER2_Pos))
                | (PIN_IS_ALTERNATE << GPIO_MODER_MODER2_Pos);

    /* PD12 and PD14 are outputs for the LEDs. */
    GPIOD_MODER = (GPIOD_MODER & ~((3u << GPIO_MODER_MODER12_Pos)
                                 | (3u << GPIO_MODER_MODER14_Pos)))
                | (PIN_IS_OUTPUT << GPIO_MODER_MODER12_Pos)
                | (PIN_IS_OUTPUT << GPIO_MODER_MODER14_Pos);

    /* Transmit only. We never receive, so nobody can attack us through this port. */
    USART2_BRR = BRR_115200_BAUD;
    USART2_CR1 = USART_CR1_UE | USART_CR1_TE;
}

static void print_char(char c)
{
    while ((USART2_SR & USART_SR_TXE) == 0) {
    }
    USART2_DR = (uint8_t)c;
}

void print(const char *text)
{
    while (*text != '\0') {
        print_char(*text++);
    }
}

void print_number(uint32_t number)
{
    char digits[10];  /* the largest value, 4294967295, has 10 digits */
    int count = 0;

    /* Dividing by 10 gives the digits from right to left, so store them first. */
    do {
        digits[count++] = (char)('0' + number % 10);
        number /= 10;
    } while (number > 0);

    while (count > 0) {
        print_char(digits[--count]);
    }
}

/* Wait until the last byte has really left the pin. */
void print_wait_until_sent(void)
{
    while ((USART2_SR & USART_SR_TC) == 0) {
    }
}

void green_led_toggle(void)
{
    GPIOD_ODR ^= GPIO_ODR_ODR12;
}

void red_led_on(void)
{
    GPIOD_ODR |= GPIO_ODR_ODR14;
}
