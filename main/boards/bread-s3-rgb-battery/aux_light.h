#ifndef _AUX_LIGHT_H_
#define _AUX_LIGHT_H_

#include "mcp_server.h"
#include "adc_battery_monitor.h"
#include "rgb_led.h"
#include "config.h"

#include <esp_timer.h>
#include <esp_log.h>
#include <atomic>
#include <string>

// LED2 có 2 chế độ:
//  - Báo pin (mặc định): xanh lá > 50%, vàng 20–50%, đỏ nhấp nháy < 20%. Sáng mờ để tiết kiệm pin.
//  - Đèn giọng nói: AI gọi công cụ MCP để bật màu bất kỳ, tắt đèn, hoặc quay về báo pin.
class AuxLight {
public:
    AuxLight(RgbLed* led, AdcBatteryMonitor* battery) : led_(led), battery_(battery) {
        esp_timer_create_args_t args = {};
        args.callback = [](void* arg) { static_cast<AuxLight*>(arg)->OnTick(); };
        args.arg = this;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "aux_light";
        ESP_ERROR_CHECK(esp_timer_create(&args, &timer_));
        ESP_ERROR_CHECK(esp_timer_start_periodic(timer_, 500 * 1000));
        RegisterTools();
    }

private:
    static constexpr const char* TAG = "AuxLight";
    static constexpr uint8_t kBatteryBrightness = 25;  // % khi ở chế độ báo pin

    RgbLed* led_;
    AdcBatteryMonitor* battery_;
    esp_timer_handle_t timer_ = nullptr;
    std::atomic<bool> manual_{false};
    bool blink_on_ = false;

    void OnTick() {
        if (manual_) {
            return;
        }
        int level = battery_->GetBatteryLevel();
        if (level > BATTERY_LEVEL_GOOD) {
            led_->SetColor(0, 255, 0, kBatteryBrightness);
        } else if (level >= BATTERY_LEVEL_LOW) {
            led_->SetColor(255, 140, 0, kBatteryBrightness);
        } else {
            blink_on_ = !blink_on_;
            if (blink_on_) {
                led_->SetColor(255, 0, 0, 60);
            } else {
                led_->Off();
            }
        }
    }

    static int Clamp(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

    void RegisterTools() {
        auto& mcp = McpServer::GetInstance();

        mcp.AddTool("self.light.set_color",
            "Turn on the device's RGB light with a color. Use when the user asks to turn on the light "
            "or change its color. Convert color names to RGB, e.g. red=(255,0,0), green=(0,255,0), "
            "blue=(0,0,255), purple=(150,0,255), yellow=(255,180,0), white=(255,255,255). "
            "brightness is a percentage.",
            PropertyList({
                Property("r", kPropertyTypeInteger, 0, 255),
                Property("g", kPropertyTypeInteger, 0, 255),
                Property("b", kPropertyTypeInteger, 0, 255),
                Property("brightness", kPropertyTypeInteger, 100, 1, 100),
            }),
            [this](const PropertyList& p) -> ReturnValue {
                manual_ = true;
                led_->SetColor(Clamp(p["r"].value<int>()), Clamp(p["g"].value<int>()),
                               Clamp(p["b"].value<int>()), p["brightness"].value<int>());
                return true;
            });

        mcp.AddTool("self.light.turn_off",
            "Turn off the device's RGB light completely.",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue {
                manual_ = true;
                led_->Off();
                return true;
            });

        mcp.AddTool("self.light.show_battery",
            "Return the RGB light to battery indicator mode (green = good, yellow = medium, "
            "blinking red = low). Use when the user asks to show the battery on the light.",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue {
                manual_ = false;
                OnTick();
                return true;
            });

        mcp.AddTool("self.battery.get_level",
            "Get the current battery level of the device in percent.",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue {
                return std::string("{\"level\": ") + std::to_string(battery_->GetBatteryLevel()) + "}";
            });
    }
};

#endif // _AUX_LIGHT_H_
