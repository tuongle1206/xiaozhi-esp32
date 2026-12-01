#ifndef _RGB_LED_H_
#define _RGB_LED_H_

#include <driver/gpio.h>
#include <driver/ledc.h>
#include <mutex>

// Một LED RGB 4 chân thường, điều khiển 3 kênh PWM (LEDC).
class RgbLed {
public:
    RgbLed(gpio_num_t r, gpio_num_t g, gpio_num_t b, ledc_channel_t first_channel, bool common_anode)
        : first_channel_(first_channel) {
        static bool timer_ready = false;
        if (!timer_ready) {
            ledc_timer_config_t t = {};
            t.speed_mode = LEDC_LOW_SPEED_MODE;
            t.duty_resolution = LEDC_TIMER_8_BIT;
            t.timer_num = kTimer;
            t.freq_hz = 5000;
            t.clk_cfg = LEDC_AUTO_CLK;
            ESP_ERROR_CHECK(ledc_timer_config(&t));
            timer_ready = true;
        }

        gpio_num_t pins[3] = {r, g, b};
        for (int i = 0; i < 3; i++) {
            ledc_channel_config_t c = {};
            c.gpio_num = pins[i];
            c.speed_mode = LEDC_LOW_SPEED_MODE;
            c.channel = (ledc_channel_t)(first_channel_ + i);
            c.timer_sel = kTimer;
            c.duty = 0;
            c.hpoint = 0;
            c.flags.output_invert = common_anode ? 1 : 0;
            ESP_ERROR_CHECK(ledc_channel_config(&c));
        }
    }

    // r, g, b: 0..255; brightness: 0..100 (%)
    void SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness = 100) {
        std::lock_guard<std::mutex> lock(mutex_);
        uint8_t v[3] = {r, g, b};
        for (int i = 0; i < 3; i++) {
            auto ch = (ledc_channel_t)(first_channel_ + i);
            ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, (uint32_t)v[i] * brightness / 100);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
        }
    }

    void Off() { SetColor(0, 0, 0); }

private:
    static constexpr ledc_timer_t kTimer = LEDC_TIMER_2;
    ledc_channel_t first_channel_;
    std::mutex mutex_;
};

#endif // _RGB_LED_H_
