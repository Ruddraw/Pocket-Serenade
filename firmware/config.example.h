#pragma once
// Copy this file to config.h (git-ignored) and fill it in.

// --- Your relay (see README, step 1) ---
#define PIKO_URL "https://YOUR-WORKER.YOUR-SUBDOMAIN.workers.dev"  // printed by `npx wrangler deploy`
#define PIKO_KEY "same-value-you-gave-wrangler-secret-put-KEY"
#define PIKO_SENDER "SENDER-NAME"  // the person who sends you notes; shown on screen: "1 NEW from SENDER-NAME"

// --- Your hardware (defaults = stock PikoBot, ESP32-C3) ---
#define PIKO_TAP 1               // touch sensor or button GPIO
#define PIKO_TAP_ACTIVE_LOW 0    // 0 = reads HIGH when touched (TTP223 touch pad); 1 = button to GND (e.g. a BOOT button)
#define PIKO_BUZZER 2            // passive buzzer GPIO
#define PIKO_SDA 20              // OLED I2C data
#define PIKO_SCL 21              // OLED I2C clock
// 128x64 I2C OLED driver from U8g2. Most 1.3" screens are SH1106, most 0.96" are SSD1306.
#define PIKO_DISPLAY U8G2_SH1106_128X64_NONAME_F_HW_I2C
// #define PIKO_DISPLAY U8G2_SSD1306_128X64_NONAME_F_HW_I2C
