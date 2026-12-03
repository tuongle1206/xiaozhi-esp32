#include "wifi_board.h"
#include "music_codec.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "adc_battery_monitor.h"

#include "strip_light.h"

#include <esp_log.h>

#define TAG "BreadS3RgbBattery"

// ESP32-S3 N16R8 + INMP441 + MAX98357A + 7 LED WS2812B, chạy pin.
// Không màn hình, chỉ dùng nút BOOT có sẵn trên DevKit.
class BreadS3RgbBatteryBoard : public WifiBoard {
private:
    Button boot_button_;
    AudioLevels audio_levels_{AUDIO_OUTPUT_SAMPLE_RATE};
    MicLevel mic_level_{AUDIO_INPUT_SAMPLE_RATE};
    AdcBatteryMonitor* battery_monitor_ = nullptr;
    StripLight* strip_light_ = nullptr;

    void InitializeButtons() {
        // Bấm BOOT: lúc khởi động -> vào chế độ cài WiFi; bình thường -> bắt đầu/ngắt hội thoại
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
    }

    void InitializeBattery() {
        battery_monitor_ = new AdcBatteryMonitor(
            BATTERY_ADC_UNIT, BATTERY_ADC_CHANNEL,
            BATTERY_UPPER_RESISTOR, BATTERY_LOWER_RESISTOR,
            GPIO_NUM_NC);
    }

    void InitializeLeds() {
        strip_light_ = new StripLight(battery_monitor_, audio_levels_, mic_level_);   // đăng ký luôn công cụ MCP
    }

public:
    BreadS3RgbBatteryBoard() : boot_button_(BOOT_BUTTON_GPIO) {
        InitializeButtons();
        InitializeBattery();
        InitializeLeds();
    }

    virtual Led* GetLed() override {
        return strip_light_;
    }

    virtual AudioCodec* GetAudioCodec() override {
        static MusicCodec audio_codec(audio_levels_, mic_level_, AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT,
            AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        return &audio_codec;
    }

    virtual bool GetBatteryLevel(int& level, bool& charging, bool& discharging) override {
        if (battery_monitor_ == nullptr) {
            return false;
        }
        charging = battery_monitor_->IsCharging();
        discharging = battery_monitor_->IsDischarging();
        level = battery_monitor_->GetBatteryLevel();
        return true;
    }
};

DECLARE_BOARD(BreadS3RgbBatteryBoard);
