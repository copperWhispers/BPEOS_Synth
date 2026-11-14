/* stm32f446_regs.h - minimal STM32F446 register map (RM0390). No HAL, no CMSIS device header.
 * Only what this firmware touches. Offsets from RM0390 rev 6; [CHECK] if you add peripherals. */
#ifndef STM32F446_REGS_H
#define STM32F446_REGS_H
#include <stdint.h>

#define REG32(a) (*(volatile uint32_t *)(a))

/* ---- base addresses (RM0390 section 2.2.2) ---- */
#define GPIOA_BASE  0x40020000u
#define GPIOB_BASE  0x40020400u
#define GPIOC_BASE  0x40020800u
#define RCC_BASE    0x40023800u
#define FLASH_BASE_R 0x40023C00u
#define PWR_BASE    0x40007000u
#define USART1_BASE 0x40011000u
#define USART2_BASE 0x40004400u
#define SPI2_BASE   0x40003800u
#define ADC1_BASE   0x40012000u
#define DMA1_BASE   0x40026000u
#define DMA2_BASE   0x40026400u

/* ---- GPIO ---- */
typedef struct { volatile uint32_t MODER, OTYPER, OSPEEDR, PUPDR, IDR, ODR, BSRR, LCKR, AFR[2]; } gpio_t;
#define GPIOA ((gpio_t *)GPIOA_BASE)
#define GPIOB ((gpio_t *)GPIOB_BASE)
#define GPIOC ((gpio_t *)GPIOC_BASE)
#define GPIO_MODE_IN  0u
#define GPIO_MODE_OUT 1u
#define GPIO_MODE_AF  2u
#define GPIO_MODE_AN  3u

/* ---- USART / SPI(I2S) ---- */
typedef struct { volatile uint32_t SR, DR, BRR, CR1, CR2, CR3, GTPR; } usart_t;
#define USART1 ((usart_t *)USART1_BASE)
#define USART2 ((usart_t *)USART2_BASE)
#define USART_SR_ORE  (1u << 3)
#define USART_SR_RXNE (1u << 5)
#define USART_SR_TXE  (1u << 7)
#define USART_CR1_RE     (1u << 2)
#define USART_CR1_TE     (1u << 3)
#define USART_CR1_RXNEIE (1u << 5)
#define USART_CR1_TXEIE  (1u << 7)
#define USART_CR1_UE     (1u << 13)

typedef struct { volatile uint32_t CR1, CR2, SR, DR, CRCPR, RXCRCR, TXCRCR, I2SCFGR, I2SPR; } spi_t;
#define SPI2 ((spi_t *)SPI2_BASE)

/* ---- ADC (RM0390 section 13.13) ---- */
typedef struct { volatile uint32_t SR, CR1, CR2, SMPR1, SMPR2, JOFR[4], HTR, LTR, SQR1, SQR2, SQR3,
                 JSQR, JDR[4], DR; } adc_t;
#define ADC1    ((adc_t *)ADC1_BASE)
#define ADC_CCR REG32(0x40012304u)     /* common control: ADCPRE bits 17:16 */
#define ADC_SR_EOC     (1u << 1)
#define ADC_CR2_ADON   (1u << 0)
#define ADC_CR2_SWSTART (1u << 30)

/* ---- I2C v1 (RM0390 section 24.6) ---- */
typedef struct { volatile uint32_t CR1, CR2, OAR1, OAR2, DR, SR1, SR2, CCR, TRISE, FLTR; } i2c_t;
#define I2C_CR1_PE    (1u << 0)
#define I2C_CR1_START (1u << 8)
#define I2C_CR1_STOP  (1u << 9)
#define I2C_CR1_SWRST (1u << 15)
#define I2C_SR1_SB    (1u << 0)
#define I2C_SR1_ADDR  (1u << 1)
#define I2C_SR1_BTF   (1u << 2)
#define I2C_SR1_TXE   (1u << 7)
#define I2C_SR1_AF    (1u << 10)
#define I2C_SR2_BUSY  (1u << 1)

/* ---- RCC ---- */
#define RCC_CR         REG32(RCC_BASE + 0x00)
#define RCC_PLLCFGR    REG32(RCC_BASE + 0x04)
#define RCC_CFGR       REG32(RCC_BASE + 0x08)
#define RCC_AHB1ENR    REG32(RCC_BASE + 0x30)
#define RCC_APB1ENR    REG32(RCC_BASE + 0x40)
#define RCC_APB2ENR    REG32(RCC_BASE + 0x44)
#define RCC_PLLI2SCFGR REG32(RCC_BASE + 0x84)
#define RCC_DCKCFGR    REG32(RCC_BASE + 0x8C)
#define RCC_DCKCFGR2   REG32(RCC_BASE + 0x94)
#define RCC_CR_HSEON     (1u << 16)
#define RCC_CR_HSERDY    (1u << 17)
#define RCC_CR_HSEBYP    (1u << 18)
#define RCC_CR_PLLON     (1u << 24)
#define RCC_CR_PLLRDY    (1u << 25)
#define RCC_CR_PLLI2SON  (1u << 26)
#define RCC_CR_PLLI2SRDY (1u << 27)
#define RCC_AHB1ENR_DMA1EN (1u << 21)
#define RCC_APB1ENR_USART2EN (1u << 17)
#define RCC_APB1ENR_SPI2EN   (1u << 14)
#define RCC_APB1ENR_PWREN    (1u << 28)
#define RCC_APB2ENR_USART1EN (1u << 4)
#define RCC_APB2ENR_ADC1EN   (1u << 8)
#define RCC_APB1ENR_I2C1EN   (1u << 21)

#define FLASH_ACR REG32(FLASH_BASE_R + 0x00)
#define PWR_CR    REG32(PWR_BASE + 0x00)

/* ---- DMA ---- */
typedef struct { volatile uint32_t CR, NDTR, PAR, M0AR, M1AR, FCR; } dma_stream_t;
typedef struct { volatile uint32_t LISR, HISR, LIFCR, HIFCR; dma_stream_t S[8]; } dma_t;
#define DMA1 ((dma_t *)DMA1_BASE)
#define DMA_CR_EN      (1u << 0)
#define DMA_CR_TEIE    (1u << 2)
#define DMA_CR_HTIE    (1u << 3)
#define DMA_CR_TCIE    (1u << 4)
#define DMA_CR_DIR_M2P (1u << 6)
#define DMA_CR_CIRC    (1u << 8)
#define DMA_CR_MINC    (1u << 10)
#define DMA_CR_PSIZE16 (1u << 11)
#define DMA_CR_MSIZE16 (1u << 13)
#define DMA_CR_PL(x)    ((uint32_t)(x) << 16)
#define DMA_CR_CHSEL(x) ((uint32_t)(x) << 25)
/* Flag bits for streams 0 and 4 (bits 5:0 of LISR/HISR). Streams 1/5, 2/6, 3/7 sit at 6, 16, 22. */
#define DMA_TEIF (1u << 3)
#define DMA_HTIF (1u << 4)
#define DMA_TCIF (1u << 5)
#define DMA_ALLF 0x3Du

/* ---- Cortex-M4 core ---- */
#define SCB_CPACR  REG32(0xE000ED88u)
#define SCB_CFSR   REG32(0xE000ED28u)
#define SCB_HFSR   REG32(0xE000ED2Cu)
#define SCB_MMFAR  REG32(0xE000ED34u)
#define SCB_BFAR   REG32(0xE000ED38u)
#define DEMCR      REG32(0xE000EDFCu)
#define DWT_CTRL   REG32(0xE0001000u)
#define DWT_CYCCNT REG32(0xE0001004u)
#define NVIC_ISER(n) REG32(0xE000E100u + 4u * (n))

/* IRQ numbers (RM0390 table 38) */
#define DMA1_Stream4_IRQn 15u
#define USART1_IRQn       37u
#define USART2_IRQn       38u

/* ---- tiny helpers ---- */
static inline void gpio_clock_on(gpio_t *g) { RCC_AHB1ENR |= 1u << (((uint32_t)g - GPIOA_BASE) / 0x400u); }
static inline void gpio_mode(gpio_t *g, unsigned pin, unsigned mode, unsigned af) {
  g->MODER = (g->MODER & ~(3u << (2 * pin))) | (mode << (2 * pin));
  if (mode == GPIO_MODE_AF)
    g->AFR[pin >> 3] = (g->AFR[pin >> 3] & ~(0xFu << (4 * (pin & 7)))) | (af << (4 * (pin & 7)));
}
static inline void gpio_pull(gpio_t *g, unsigned pin, unsigned pupd) {   /* 0 none, 1 up, 2 down */
  g->PUPDR = (g->PUPDR & ~(3u << (2 * pin))) | (pupd << (2 * pin));
}
static inline void gpio_speed(gpio_t *g, unsigned pin, unsigned spd) {   /* 0 low .. 3 very high */
  g->OSPEEDR = (g->OSPEEDR & ~(3u << (2 * pin))) | (spd << (2 * pin));
}
static inline void gpio_open_drain(gpio_t *g, unsigned pin) { g->OTYPER |= 1u << pin; }
static inline unsigned gpio_read(gpio_t *g, unsigned pin) { return (g->IDR >> pin) & 1u; }
static inline void gpio_set(gpio_t *g, unsigned pin)   { g->BSRR = 1u << pin; }
static inline void gpio_clear(gpio_t *g, unsigned pin) { g->BSRR = 1u << (pin + 16); }
static inline void nvic_enable(unsigned irq) { NVIC_ISER(irq >> 5) = 1u << (irq & 31); }
/* 4 implemented priority bits live in the top nibble of each IPR byte. 0 = most urgent. */
static inline void nvic_set_priority(unsigned irq, unsigned prio) {
  *(volatile uint8_t *)(0xE000E400u + irq) = (uint8_t)(prio << 4);
}
#endif
