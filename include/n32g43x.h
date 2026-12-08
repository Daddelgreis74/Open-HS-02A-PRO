#ifndef N32G43X_H
#define N32G43X_H

#include <stdint.h>

/* Core System Control Block & SysTick */
#define SCB_VTOR        (*(volatile uint32_t *)0xE000ED08U)
#define SCB_CPACR       (*(volatile uint32_t *)0xE000ED88U)

#define SYSTICK_CTRL    (*(volatile uint32_t *)0xE000E010U)
#define SYSTICK_LOAD    (*(volatile uint32_t *)0xE000E014U)
#define SYSTICK_VAL     (*(volatile uint32_t *)0xE000E018U)

/* NVIC Interrupt Clear-Enable / Clear-Pending */
#define NVIC_ICER       ((volatile uint32_t *)0xE000E180U)
#define NVIC_ICPR       ((volatile uint32_t *)0xE000E280U)

/* RCC (0x40021000) */
typedef struct {
    volatile uint32_t CTRL;       /* +0x00 */
    volatile uint32_t CFG;        /* +0x04 */
    volatile uint32_t CLKINT;     /* +0x08 */
    volatile uint32_t APB2PRST;   /* +0x0C */
    volatile uint32_t APB1PRST;   /* +0x10 */
    volatile uint32_t AHBPCLKEN;  /* +0x14 */
    volatile uint32_t APB2PCLKEN; /* +0x18 */
    volatile uint32_t APB1PCLKEN; /* +0x1C */
    volatile uint32_t _res0[3];   /* +0x20..+0x28 */
    volatile uint32_t CFG2;       /* +0x2C */
} RCC_TypeDef;

#define RCC ((RCC_TypeDef *)0x40021000U)

#define RCC_AHB_ADC     (1U << 12)
#define RCC_APB1_TIM2   (1U << 0)
#define RCC_APB2_AFIO   (1U << 0)
#define RCC_APB2_IOPA   (1U << 2)
#define RCC_APB2_IOPB   (1U << 3)
#define RCC_APB2_IOPC   (1U << 4)
#define RCC_APB2_IOPD   (1U << 5)
#define RCC_APB2_TIM1   (1U << 11)

/* TIM1 (0x40012C00) */
typedef struct {
    volatile uint32_t CTRL1;   /* +0x00 */
    volatile uint32_t CTRL2;   /* +0x04 */
    volatile uint32_t SMCTRL;  /* +0x08 */
    volatile uint32_t DINTEN;  /* +0x0C */
    volatile uint32_t STS;     /* +0x10 */
    volatile uint32_t EVTGEN;  /* +0x14 */
    volatile uint32_t CCMOD1;  /* +0x18 */
    volatile uint32_t CCMOD2;  /* +0x1C */
    volatile uint32_t CCEN;    /* +0x20 */
    volatile uint32_t CNT;     /* +0x24 */
    volatile uint32_t PSC;     /* +0x28 */
    volatile uint32_t AR;      /* +0x2C */
    volatile uint32_t REPCNT;  /* +0x30 */
    volatile uint32_t CCDAT1;  /* +0x34 */
    volatile uint32_t CCDAT2;  /* +0x38 */
    volatile uint32_t CCDAT3;  /* +0x3C */
    volatile uint32_t CCDAT4;  /* +0x40 */
    volatile uint32_t BKDT;    /* +0x44 */
} TIM_TypeDef;

#define TIM1 ((TIM_TypeDef *)0x40012C00U)
#define TIM2 ((TIM_TypeDef *)0x40000000U)

/* ADC (0x40020800) - Nationstech N32G43x */
typedef struct {
    volatile uint32_t STS;      /* +0x00 */
    volatile uint32_t CTRL1;    /* +0x04 */
    volatile uint32_t CTRL2;    /* +0x08 */
    volatile uint32_t SAMPT1;   /* +0x0C */
    volatile uint32_t SAMPT2;   /* +0x10 */
    volatile uint32_t _res0[6]; /* +0x14..+0x28 */
    volatile uint32_t RSEQ1;    /* +0x2C */
    volatile uint32_t RSEQ2;    /* +0x30 */
    volatile uint32_t RSEQ3;    /* +0x34 */
    volatile uint32_t _res1[5]; /* +0x38..+0x48 */
    volatile uint32_t DAT;      /* +0x4C */
    volatile uint32_t _res2;    /* +0x50 */
    volatile uint32_t CALFACT;  /* +0x54 */
    volatile uint32_t CTRL3;    /* +0x58 */
} ADC_TypeDef;

#define ADC ((ADC_TypeDef *)0x40020800U)

/* FLASH (0x40022000) - Nationstech N32G43x */
typedef struct {
    volatile uint32_t AC;      /* +0x00 */
    volatile uint32_t KEY;     /* +0x04 */
    volatile uint32_t OPTKEY;  /* +0x08 */
    volatile uint32_t STS;     /* +0x0C */
    volatile uint32_t CTRL;    /* +0x10 */
    volatile uint32_t ADD;     /* +0x14 */
} FLASH_TypeDef;

#define FLASH ((FLASH_TypeDef *)0x40022000U)

/* IWDG (0x40003000) */
typedef struct {
    volatile uint32_t KEY;     /* +0x00 */
    volatile uint32_t PREDIV;  /* +0x04 */
    volatile uint32_t RELV;    /* +0x08 */
} IWDG_TypeDef;

#define IWDG ((IWDG_TypeDef *)0x40003000U)

/* GPIO (0x40010800, 0x40010C00, 0x40011400) */
typedef struct {
    volatile uint32_t PMODE;   /* +0x00: 00=Input, 01=Output, 10=AF, 11=Analog */
    volatile uint32_t POTYPE;  /* +0x04: 0=Push-Pull, 1=Open-Drain */
    volatile uint32_t SR;      /* +0x08: Slew rate */
    volatile uint32_t PUPD;    /* +0x0C: 00=None, 01=Pull-Up, 10=Pull-Down */
    volatile uint32_t PID;     /* +0x10: Port Input Data */
    volatile uint32_t POD;     /* +0x14: Port Output Data */
    volatile uint32_t PBSC;    /* +0x18: Bit Set (lower 16) / Clear (upper 16) */
    volatile uint32_t PLOCK;   /* +0x1C */
    volatile uint32_t AFL;     /* +0x20 */
    volatile uint32_t AFH;     /* +0x24 */
    volatile uint32_t PBC;     /* +0x28: Bit Clear (Reset to LOW) */
    volatile uint32_t DS;      /* +0x2C: Drive Strength */
} GPIO_TypeDef;

#define GPIOA ((GPIO_TypeDef *)0x40010800U)
#define GPIOB ((GPIO_TypeDef *)0x40010C00U)
#define GPIOD ((GPIO_TypeDef *)0x40011400U)

#define GPIO_MODE_INPUT   0x0U
#define GPIO_MODE_OUTPUT  0x1U
#define GPIO_MODE_AF      0x2U
#define GPIO_MODE_ANALOG  0x3U

#define GPIO_PUPD_NONE    0x0U
#define GPIO_PUPD_UP      0x1U
#define GPIO_PUPD_DOWN    0x2U

static inline void gpio_config_pin(GPIO_TypeDef *port, uint32_t pin, uint32_t mode, uint32_t pupd, uint32_t otype_od)
{
    uint32_t shift2 = pin * 2U;
    port->PMODE  = (port->PMODE  & ~(0x3U << shift2)) | ((mode & 0x3U) << shift2);
    port->PUPD   = (port->PUPD   & ~(0x3U << shift2)) | ((pupd & 0x3U) << shift2);
    port->POTYPE = (port->POTYPE & ~(1U   << pin))    | ((otype_od & 1U) << pin);
    if (mode == GPIO_MODE_OUTPUT || mode == GPIO_MODE_AF) {
        port->DS = (port->DS & ~(0x3U << shift2)) | (0x1U << shift2);
    }
}

static inline void gpio_set_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af)
{
    uint32_t shift4 = (pin & 7U) * 4U;
    if (pin < 8U) {
        port->AFL = (port->AFL & ~(0xFU << shift4)) | ((af & 0xFU) << shift4);
    } else {
        port->AFH = (port->AFH & ~(0xFU << shift4)) | ((af & 0xFU) << shift4);
    }
}

static inline void gpio_high(GPIO_TypeDef *port, uint32_t pin)
{
    port->PBSC = (1U << pin);
}

static inline void gpio_low(GPIO_TypeDef *port, uint32_t pin)
{
    port->PBC = (1U << pin);
}

static inline uint32_t gpio_read(GPIO_TypeDef *port, uint32_t pin)
{
    return (port->PID >> pin) & 1U;
}

uint32_t millis(void);
void delay_ms(uint32_t ms);

static inline void delay_us(uint32_t us)
{
    /* Approximate busy-wait at 8 MHz HSI */
    for (uint32_t i = 0; i < us * 2U; i++) {
        __asm volatile ("nop");
    }
}

#endif /* N32G43X_H */
