#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "adc_battery_monitor.h"

#include "rgb_led.h"
#include "status_led.h"
#include "aux_light.h"

#include <esp_log.h>

#define TAG "BreadS3RgbBattery"

// ESP32-S3 N16R8 + INMP441 + MAX98357A + 2 LED RGB 4 chân, chạy pin.
// Không màn hình, chỉ dùng nút BOOT có sẵn trên DevKit.
class BreadS3RgbBatteryBoard : public WifiBoard {
private:
    Button boot_button_;
    AdcBatteryMonitor* battery_monitor_ = nullptr;
    RgbLed* status_rgb_ = nullptr;
    RgbLed* aux_rgb_ = nullptr;
    StatusLed* status_led_ = nullptr;
    AuxLight* aux_light_ = nullptr;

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
        status_rgb_ = new RgbLed(STATUS_LED_R_GPIO, STATUS_LED_G_GPIO, STATUS_LED_B_GPIO,
                                 LEDC_CHANNEL_2, RGB_LED_COMMON_ANODE);   // kênh 2,3,4
        aux_rgb_ = new RgbLed(AUX_LED_R_GPIO, AUX_LED_G_GPIO, AUX_LED_B_GPIO,
                              LEDC_CHANNEL_5, RGB_LED_COMMON_ANODE);      // kênh 5,6,7
        status_led_ = new StatusLed(status_rgb_);
        aux_light_ = new AuxLight(aux_rgb_, battery_monitor_);           // đăng ký công cụ MCP
    }

public:
    BreadS3RgbBatteryBoard() : boot_button_(BOOT_BUTTON_GPIO) {
        InitializeButtons();
        InitializeBattery();
        InitializeLeds();
    }

    virtual Led* GetLed() override {
        return status_led_;
    }

    virtual AudioCodec* GetAudioCodec() override {
        static NoAudioCodecSimplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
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
