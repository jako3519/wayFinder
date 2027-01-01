#pragma once

/* Pins from Waveshare ESP32-S3-Touch-LCD-2.8 wiki and official demo. */

#define PIN_LCD_MOSI 45
#define PIN_LCD_SCLK 40
#define PIN_LCD_CS   42
#define PIN_LCD_DC   41
#define PIN_LCD_RST  39
#define PIN_LCD_BL   5

#define PIN_TP_SDA 1
#define PIN_TP_SCL 3
#define PIN_TP_INT 4
#define PIN_TP_RST 2
#define TOUCH_ADDR_CST328  0x1A
#define TOUCH_ADDR_CST3530 0x58

#define PIN_I2C_SDA 11
#define PIN_I2C_SCL 10
#define RTC_ADDR 0x51

#define PIN_SD_CLK 14
#define PIN_SD_CMD 17
#define PIN_SD_D0  16
#define PIN_SD_CS  21

#define PIN_BAT_ADC 8
#define PIN_PWR_KEY 6
#define PIN_PWR_HOLD 7
#define PIN_BOOT 0

#define PIN_GNSS_TX 43
#define PIN_GNSS_RX 44
#define GNSS_BAUD 9600
#define GNSS_UART UART_NUM_1

#define LCD_H_RES 240
#define LCD_V_RES 320
