#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>
#include <esp_adc/adc_oneshot.h>

// ESP32-S3 N16R8 + INMP441 + MAX98357A + 7 LED WS2812B, chạy pin Li-ion 1S
// Lưu ý: GPIO35/36/37 bị PSRAM octal chiếm, không dùng.

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// Micro INMP441 (L/R nối GND, VDD 3V3)
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_5
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_6

// Ampli MAX98357A (VIN lấy thẳng từ pin, SD và GAIN bỏ trống)
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_38
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_40
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_42

// Nút BOOT có sẵn trên DevKit (không có nút rời)
#define BOOT_BUTTON_GPIO        GPIO_NUM_0

// 7 bóng WS2812B nối tiếp: bóng 1–5 là vòng tròn (trạng thái AI), bóng 6–7 là đoạn nhỏ (pin + giọng nói)
#define LED_STRIP_GPIO          GPIO_NUM_8
#define LED_STRIP_COUNT         7
#define LED_RING_COUNT          5

// Cắt nguồn dải LED: GPIO9 -> NPN -> MOSFET kênh P. Mức cao = có nguồn
#define LED_POWER_GPIO          GPIO_NUM_9
#define LED_POWER_ACTIVE_HIGH   true

#define LED_RING_BRIGHTNESS     30      // độ sáng đèn trạng thái trên vòng tròn (%), 100 = sáng gốc
#define LED_MAX_CURRENT_MA      150     // giới hạn dòng cả dải
#define LED_IDLE_TIMEOUT_MS     30000   // lệnh đèn đến muộn lúc chờ: quá lâu thì về báo pin

// Chờ quá lâu thì ngủ sâu (deep sleep) để tiết kiệm pin; bấm BOOT để thức dậy
#define DEEP_SLEEP_TIMEOUT_S    600

// Đo pin: VBAT -> 100k -> GPIO10 -> 100k -> GND  (GPIO10 = ADC1 kênh 9)
#define BATTERY_ADC_UNIT        ADC_UNIT_1
#define BATTERY_ADC_CHANNEL     ADC_CHANNEL_9
#define BATTERY_UPPER_RESISTOR  100000.0f
#define BATTERY_LOWER_RESISTOR  100000.0f

// Ngưỡng màu pin (%)
#define BATTERY_LEVEL_GOOD      50
#define BATTERY_LEVEL_LOW       20

#endif // _BOARD_CONFIG_H_
