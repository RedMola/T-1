#pragma once
// Hardware map: LILYGO T-Embed CC1101 Plus (ESP32-S3-WROOM-1-N16R8)

// ---- Power ----
#define PIN_PWR_EN 15  // HIGH = 3V3 rail for CC1101, WS2812, IR and speaker amp
#define PIN_I2C_SDA 8
#define PIN_I2C_SCL 18

// ---- Display: ST7789 170x320, used in landscape (320x170) ----
#define PIN_LCD_CS 41
#define PIN_LCD_DC 16
#define PIN_LCD_RST -1
#define PIN_LCD_BL 21
#define DISP_W 320
#define DISP_H 170

// ---- Shared SPI bus (display + CC1101 + SD) ----
#define PIN_SPI_SCLK 11
#define PIN_SPI_MOSI 9
#define PIN_SPI_MISO 10

// ---- CC1101 ----
#define PIN_CC_CS 12
#define PIN_CC_GDO0 3
#define PIN_CC_GDO2 38
#define PIN_CC_SW0 48
#define PIN_CC_SW1 47

// ---- Input ----
#define PIN_ENC_A 4
#define PIN_ENC_B 5
#define PIN_ENC_KEY 0  // also the BOOT strap pin
#define PIN_USER_KEY 6
#define ENCODER_INVERT 0  // set to 1 when turning the wheel moves the menu the wrong way

// ---- Infrared ----
#define PIN_IR_TX 2
#define PIN_IR_RX 1

// ---- RGB LEDs ----
#define PIN_LED_DATA 14
#define LED_COUNT 8

// ---- microSD ----
#define PIN_SD_CS 13

// ---- nRF24L01 expansion header (module is not on the board) ----
// GPIO43/44 are also UART0 TX/RX. Using the nRF24 disables the UART console.
#define PIN_NRF_CS 44
#define PIN_NRF_CE 43

// ---- Speaker (MAX98357A) and microphone (SPM1423HM4H) ----
#define PIN_SPK_BCLK 46
#define PIN_SPK_LRCK 40
#define PIN_SPK_DATA 7
#define PIN_MIC_CLK 39
#define PIN_MIC_DATA 42

// ---- Battery gauge, charger, NFC and PN532 share I2C ----
#define BATT_I2C_ADDR 0x55
#define CHARGER_I2C_ADDR 0x6B
#define PN532_I2C_ADDR 0x24

#define FW_NAME "T-Embed CC1101 Plus"
#define FW_VERSION "1.1.0"
