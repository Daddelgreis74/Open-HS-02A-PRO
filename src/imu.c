#include "imu.h"
#include "n32g43x.h"

/* Verified Bitbang I2C pins on GPIOA */
#define PIN_I2C_SCL 9U
#define PIN_I2C_SDA 10U

#define MSA311_ADDR_7BIT 0x62U
#define KXTJ3_ADDR_7BIT  0x0EU

static inline void sda_out(void) { gpio_config_pin(GPIOA, PIN_I2C_SDA, GPIO_MODE_OUTPUT, GPIO_PUPD_UP, 1); }
static inline void sda_in(void)  { gpio_config_pin(GPIOA, PIN_I2C_SDA, GPIO_MODE_INPUT,  GPIO_PUPD_UP, 0); }

static void i2c_start(void)
{
    sda_out();
    gpio_high(GPIOA, PIN_I2C_SDA);
    gpio_high(GPIOA, PIN_I2C_SCL);
    delay_us(4);
    gpio_low(GPIOA, PIN_I2C_SDA);
    delay_us(4);
    gpio_low(GPIOA, PIN_I2C_SCL);
}

static void i2c_stop(void)
{
    sda_out();
    gpio_low(GPIOA, PIN_I2C_SDA);
    gpio_low(GPIOA, PIN_I2C_SCL);
    delay_us(4);
    gpio_high(GPIOA, PIN_I2C_SCL);
    delay_us(4);
    gpio_high(GPIOA, PIN_I2C_SDA);
    delay_us(4);
}

static uint8_t i2c_write_byte(uint8_t b)
{
    sda_out();
    for (uint8_t i = 0; i < 8; i++) {
        if (b & 0x80U) gpio_high(GPIOA, PIN_I2C_SDA);
        else           gpio_low(GPIOA, PIN_I2C_SDA);
        delay_us(2);
        gpio_high(GPIOA, PIN_I2C_SCL);
        delay_us(4);
        gpio_low(GPIOA, PIN_I2C_SCL);
        delay_us(2);
        b <<= 1;
    }
    /* Read ACK */
    sda_in();
    delay_us(2);
    gpio_high(GPIOA, PIN_I2C_SCL);
    delay_us(4);
    uint8_t nack = (uint8_t)gpio_read(GPIOA, PIN_I2C_SDA);
    gpio_low(GPIOA, PIN_I2C_SCL);
    return nack == 0U;
}

static uint8_t i2c_read_byte(uint8_t ack)
{
    uint8_t val = 0;
    sda_in();
    for (uint8_t i = 0; i < 8; i++) {
        gpio_low(GPIOA, PIN_I2C_SCL);
        delay_us(4);
        gpio_high(GPIOA, PIN_I2C_SCL);
        val = (uint8_t)((val << 1) | gpio_read(GPIOA, PIN_I2C_SDA));
        delay_us(2);
    }
    gpio_low(GPIOA, PIN_I2C_SCL);
    sda_out();
    if (ack) gpio_low(GPIOA, PIN_I2C_SDA);
    else     gpio_high(GPIOA, PIN_I2C_SDA);
    delay_us(2);
    gpio_high(GPIOA, PIN_I2C_SCL);
    delay_us(4);
    gpio_low(GPIOA, PIN_I2C_SCL);
    return val;
}

static int i2c_write_reg(uint8_t addr7, uint8_t reg, uint8_t val)
{
    i2c_start();
    if (!i2c_write_byte((uint8_t)(addr7 << 1)))      { i2c_stop(); return 0; }
    if (!i2c_write_byte(reg))                        { i2c_stop(); return 0; }
    if (!i2c_write_byte(val))                        { i2c_stop(); return 0; }
    i2c_stop();
    return 1;
}

static int i2c_read_regs(uint8_t addr7, uint8_t reg, uint8_t *buf, uint8_t len)
{
    i2c_start();
    if (!i2c_write_byte((uint8_t)(addr7 << 1)))      { i2c_stop(); return 0; }
    if (!i2c_write_byte(reg))                        { i2c_stop(); return 0; }
    i2c_start();
    if (!i2c_write_byte((uint8_t)((addr7 << 1) | 1U))) { i2c_stop(); return 0; }
    for (uint8_t i = 0; i < len; i++) {
        buf[i] = i2c_read_byte(i < (len - 1U));
    }
    i2c_stop();
    return 1;
}

imu_type_t imu_init(void)
{
    gpio_config_pin(GPIOA, PIN_I2C_SCL, GPIO_MODE_OUTPUT, GPIO_PUPD_UP, 1);
    gpio_config_pin(GPIOA, PIN_I2C_SDA, GPIO_MODE_OUTPUT, GPIO_PUPD_UP, 1);
    gpio_high(GPIOA, PIN_I2C_SCL);
    gpio_high(GPIOA, PIN_I2C_SDA);
    delay_ms(10);

    /* Probe MSA311 (0x62, Part ID 0x13 in Reg 0x01) */
    uint8_t id = 0;
    if (i2c_read_regs(MSA311_ADDR_7BIT, 0x01U, &id, 1) && id == 0x13U) {
        i2c_write_reg(MSA311_ADDR_7BIT, 0x0FU, 0x00U); /* +/-2g */
        i2c_write_reg(MSA311_ADDR_7BIT, 0x11U, 0x1EU); /* Normal mode */
        return IMU_MSA311;
    }

    /* Probe KXTJ3-1057 (0x0E, WHO_AM_I 0x35 in Reg 0x0F or CTRL_REG1 0x1B) */
    uint8_t ctrl = 0;
    if (i2c_read_regs(KXTJ3_ADDR_7BIT, 0x1BU, &ctrl, 1)) {
        i2c_write_reg(KXTJ3_ADDR_7BIT, 0x1BU, 0xC0U); /* Operating mode, 12-bit */
        return IMU_KXTJ3;
    }

    return IMU_NONE;
}

int imu_read_xyz(imu_type_t type, int16_t *x, int16_t *y, int16_t *z)
{
    uint8_t buf[6];
    if (type == IMU_MSA311) {
        if (!i2c_read_regs(MSA311_ADDR_7BIT, 0x02U, buf, 6)) return 0;
    } else if (type == IMU_KXTJ3) {
        if (!i2c_read_regs(KXTJ3_ADDR_7BIT, 0x06U, buf, 6)) return 0;
    } else {
        return 0;
    }
    *x = (int16_t)((uint16_t)buf[0] | ((uint16_t)buf[1] << 8)) >> 4;
    *y = (int16_t)((uint16_t)buf[2] | ((uint16_t)buf[3] << 8)) >> 4;
    *z = (int16_t)((uint16_t)buf[4] | ((uint16_t)buf[5] << 8)) >> 4;
    return 1;
}
