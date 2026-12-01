#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>
#include <esp_adc/adc_oneshot.h>

// ESP32-S3 N16R8 + INMP441 + MAX98357A + 2 LED RGB 4 chân, chạy pin Li-ion 1S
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

// LED RGB 4 chân. true = anode chung (chân chung nối 3V3), false = cathode chung (nối GND)
#define RGB_LED_COMMON_ANODE    true

// LED1: trạng thái AI
#define STATUS_LED_R_GPIO       GPIO_NUM_8
#define STATUS_LED_G_GPIO       GPIO_NUM_9
#define STATUS_LED_B_GPIO       GPIO_NUM_10

// LED2: báo pin + điều khiển bằng giọng nói
#define AUX_LED_R_GPIO          GPIO_NUM_11
#define AUX_LED_G_GPIO          GPIO_NUM_12
#define AUX_LED_B_GPIO          GPIO_NUM_13

// Đo pin: VBAT -> 100k -> GPIO1 -> 100k -> GND  (GPIO1 = ADC1 kênh 0)
#define BATTERY_ADC_UNIT        ADC_UNIT_1
#define BATTERY_ADC_CHANNEL     ADC_CHANNEL_0
#define BATTERY_UPPER_RESISTOR  100000.0f
#define BATTERY_LOWER_RESISTOR  100000.0f

// Ngưỡng màu pin (%)
#define BATTERY_LEVEL_GOOD      50
#define BATTERY_LEVEL_LOW       20

#endif // _BOARD_CONFIG_H_
