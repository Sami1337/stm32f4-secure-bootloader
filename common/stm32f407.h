/*
 * The hardware registers that this project uses, and nothing more.
 *
 * Every name, address and bit number comes from ST:
 *   RM0090 is the reference manual of the chip (Rev 23).
 *   PM0214 is the programming manual of the Cortex-M4 core (Rev 10).
 * The test tests/check_registers.py compares every line of this file with the
 * SVD file of the chip. A wrong or invented name makes the build fail.
 *
 * REG32(address) means: go to this address and use it as one 32 bit register.
 * volatile tells the compiler to really do every read and every write, because
 * the hardware can change the value at any time.
 *
 * A name that ends with _Pos is the number of the lowest bit of a field.
 */
#ifndef STM32F407_H
#define STM32F407_H

#include <stdint.h>

#define REG32(address) (*(volatile uint32_t *)(address))

/* RCC: the clock switches. A peripheral ignores us until its clock is on. */
#define RCC_AHB1ENR              REG32(0x40023830)  /* RM0090 7.3.10 */
#define RCC_AHB1ENR_GPIOAEN      (1u << 0)
#define RCC_AHB1ENR_GPIODEN      (1u << 3)
#define RCC_APB1ENR              REG32(0x40023840)  /* RM0090 7.3.13 */
#define RCC_APB1ENR_USART2EN     (1u << 17)

/* GPIO: what each pin does. */
#define GPIOA_MODER              REG32(0x40020000)  /* RM0090 8.4.1 */
#define GPIO_MODER_MODER2_Pos    4
#define GPIOA_AFRL               REG32(0x40020020)  /* RM0090 8.4.9 */
#define GPIO_AFRL_AFRL2_Pos      8
#define GPIOD_MODER              REG32(0x40020C00)  /* RM0090 8.4.1 */
#define GPIO_MODER_MODER12_Pos   24
#define GPIO_MODER_MODER14_Pos   28
#define GPIOD_ODR                REG32(0x40020C14)  /* RM0090 8.4.6 */
#define GPIO_ODR_ODR12           (1u << 12)
#define GPIO_ODR_ODR14           (1u << 14)

/* USART2: the serial port. */
#define USART2_SR                REG32(0x40004400)  /* RM0090 30.6.1 */
#define USART_SR_TC              (1u << 6)          /* the last bit has left the pin */
#define USART_SR_TXE             (1u << 7)          /* room for the next byte */
#define USART2_DR                REG32(0x40004404)  /* RM0090 30.6.2 */
#define USART2_BRR               REG32(0x40004408)  /* RM0090 30.6.3 */
#define USART2_CR1               REG32(0x4000440C)  /* RM0090 30.6.4 */
#define USART_CR1_TE             (1u << 3)          /* transmitter on */
#define USART_CR1_UE             (1u << 13)         /* whole USART on */

/* FLASH: erase and program the flash memory. */
#define FLASH_KEYR               REG32(0x40023C04)  /* RM0090 3.9.3 */
#define FLASH_SR                 REG32(0x40023C0C)  /* RM0090 3.9.5 */
#define FLASH_SR_WRPERR          (1u << 4)          /* the sector is write protected */
#define FLASH_SR_PGAERR          (1u << 5)          /* bad alignment */
#define FLASH_SR_PGPERR          (1u << 6)          /* wrong write size */
#define FLASH_SR_PGSERR          (1u << 7)          /* FLASH_CR was not set up first */
#define FLASH_SR_BSY             (1u << 16)         /* an operation is running */
#define FLASH_CR                 REG32(0x40023C10)  /* RM0090 3.9.7 */
#define FLASH_CR_PG              (1u << 0)          /* program mode */
#define FLASH_CR_SER             (1u << 1)          /* sector erase mode */
#define FLASH_CR_SNB_Pos         3                  /* which sector */
#define FLASH_CR_PSIZE_Pos       8                  /* how many bits per write */
#define FLASH_CR_STRT            (1u << 16)         /* start the erase */
#define FLASH_CR_LOCK            (1u << 31)         /* FLASH_CR is locked */

/* STK: SysTick, the small timer inside the Cortex-M4 core. */
#define STK_CTRL                 REG32(0xE000E010)  /* PM0214 4.5.1 */
#define STK_CTRL_ENABLE          (1u << 0)
#define STK_CTRL_TICKINT         (1u << 1)          /* interrupt when it reaches 0 */
#define STK_CTRL_CLKSOURCE       (1u << 2)          /* 1 = count the CPU clock */
#define STK_LOAD                 REG32(0xE000E014)  /* PM0214 4.5.2 */
#define STK_VAL                  REG32(0xE000E018)  /* PM0214 4.5.3 */

/* SCB: the system control block of the core. */
#define SCB_VTOR                 REG32(0xE000ED08)  /* PM0214 4.4.4, vector table address */

#endif
