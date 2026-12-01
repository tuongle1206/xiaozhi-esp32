#ifndef _STATUS_LED_H_
#define _STATUS_LED_H_

#include "led/led.h"
#include "application.h"
#include "device_state.h"
#include "rgb_led.h"

#include <esp_timer.h>
#include <atomic>

// LED1: hiển thị trạng thái AI.
//   khởi động / cài WiFi / kết nối : xanh dương nhấp nháy
//   chờ                            : xanh dương rất mờ
//   đang nghe                      : xanh lá
//   đang nói                       : tím
//   cập nhật / kích hoạt           : cam nhấp nháy
//   lỗi                            : đỏ
class StatusLed : public Led {
public:
    explicit StatusLed(RgbLed* led) : led_(led) {
        esp_timer_create_args_t args = {};
        args.callback = [](void* arg) { static_cast<StatusLed*>(arg)->OnBlink(); };
        args.arg = this;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "status_led_blink";
        ESP_ERROR_CHECK(esp_timer_create(&args, &blink_timer_));
    }

    void OnStateChanged() override {
        blinking_ = false;
        esp_timer_stop(blink_timer_);
        switch (Application::GetInstance().GetDeviceState()) {
            case kDeviceStateStarting:
            case kDeviceStateWifiConfiguring:
            case kDeviceStateConnecting:
                StartBlink(0, 0, 255);
                break;
            case kDeviceStateIdle:
                led_->SetColor(0, 0, 255, 8);
                break;
            case kDeviceStateListening:
            case kDeviceStateAudioTesting:
                led_->SetColor(0, 255, 0);
                break;
            case kDeviceStateSpeaking:
            case kDeviceStateNotifying:
                led_->SetColor(150, 0, 255);
                break;
            case kDeviceStateUpgrading:
            case kDeviceStateActivating:
                StartBlink(255, 120, 0);
                break;
            case kDeviceStateFatalError:
                led_->SetColor(255, 0, 0);
                break;
            default:
                led_->Off();
                break;
        }
    }

private:
    RgbLed* led_;
    esp_timer_handle_t blink_timer_ = nullptr;
    uint8_t r_ = 0, g_ = 0, b_ = 0;
    std::atomic<bool> on_{false};
    std::atomic<bool> blinking_{false};

    void StartBlink(uint8_t r, uint8_t g, uint8_t b) {
        r_ = r; g_ = g; b_ = b;
        on_ = true;
        blinking_ = true;
        led_->SetColor(r_, g_, b_);
        esp_timer_start_periodic(blink_timer_, 400 * 1000);
    }

    void OnBlink() {
        if (!blinking_) return;
        on_ = !on_;
        if (on_) {
            led_->SetColor(r_, g_, b_);
        } else {
            led_->Off();
        }
    }
};

#endif // _STATUS_LED_H_
