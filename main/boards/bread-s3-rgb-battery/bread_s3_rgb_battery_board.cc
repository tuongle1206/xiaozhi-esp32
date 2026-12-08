#include "wifi_board.h"
#include "music_codec.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "adc_battery_monitor.h"
#include "sleep_timer.h"

#include "strip_light.h"

#include <esp_log.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>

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
    SleepTimer* sleep_timer_ = nullptr;
    bool woke_by_button_ = false;      // bỏ qua lần bấm đánh thức khi đang Starting
    bool listen_after_wake_ = false;   // khởi động xong thì vào nghe luôn

    void InitializeButtons() {
        // Bấm BOOT: lúc khởi động -> vào chế độ cài WiFi; bình thường -> bắt đầu/ngắt hội thoại
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                // Lần bấm để đánh thức máy không tính là lệnh vào chế độ cài WiFi
                if (woke_by_button_) {
                    woke_by_button_ = false;
                    return;
                }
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

    // Chờ DEEP_SLEEP_TIMEOUT_S giây (không trò chuyện, không phát tiếng) thì ngủ sâu.
    // Đồng hồ chỉ chạy khi Application chuyển sang chế độ tiết kiệm điện (LOW_POWER).
    void InitializeSleepTimer() {
        woke_by_button_ = esp_sleep_get_wakeup_causes() & (1UL << ESP_SLEEP_WAKEUP_EXT0);
        listen_after_wake_ = woke_by_button_;
        if (woke_by_button_) {
            ESP_LOGI(TAG, "Woke up from deep sleep by BOOT button");
        }
        sleep_timer_ = new SleepTimer(-1, DEEP_SLEEP_TIMEOUT_S);
        sleep_timer_->OnEnterDeepSleepMode([this]() { EnterDeepSleep(); });
    }

    void EnterDeepSleep() {
        ESP_LOGI(TAG, "Idle for %d s, entering deep sleep", DEEP_SLEEP_TIMEOUT_S);
        strip_light_->Shutdown();
        gpio_deep_sleep_hold_en();
        // BOOT nối xuống GND khi bấm: đánh thức ở mức thấp, kéo lên trong lúc ngủ
        rtc_gpio_pullup_en(BOOT_BUTTON_GPIO);
        rtc_gpio_pulldown_dis(BOOT_BUTTON_GPIO);
        ESP_ERROR_CHECK(esp_sleep_enable_ext0_wakeup(BOOT_BUTTON_GPIO, 0));
        // SleepTimer gọi esp_deep_sleep_start() ngay sau hàm này
    }

public:
    BreadS3RgbBatteryBoard() : boot_button_(BOOT_BUTTON_GPIO) {
        InitializeButtons();
        InitializeBattery();
        InitializeLeds();
        InitializeSleepTimer();
    }

    virtual void SetPowerSaveLevel(PowerSaveLevel level) override {
        if (sleep_timer_) {
            sleep_timer_->SetEnabled(level == PowerSaveLevel::LOW_POWER);
        }
        WifiBoard::SetPowerSaveLevel(level);

        // Lần đầu về LOW_POWER ở trạng thái Idle = kích hoạt xong (HandleActivationDoneEvent).
        // Nếu máy thức dậy do bấm BOOT thì mở hội thoại luôn, như bấm BOOT thêm lần nữa.
        if (listen_after_wake_ && level == PowerSaveLevel::LOW_POWER) {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateIdle) {
                listen_after_wake_ = false;
                ESP_LOGI(TAG, "Woke by BOOT, start listening");
                app.ToggleChatState();
            }
        }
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
