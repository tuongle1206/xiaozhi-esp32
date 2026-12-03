#ifndef _STRIP_LIGHT_H_
#define _STRIP_LIGHT_H_

#include "led/led.h"
#include "application.h"
#include "device_state.h"
#include "mcp_server.h"
#include "adc_battery_monitor.h"
#include "config.h"

#include <driver/gpio.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <led_strip.h>

#include <algorithm>
#include <array>
#include <expected>
#include <mutex>
#include <string>

// 7 bóng WS2812B nối tiếp, chia 2 đoạn:
//  - Vòng tròn (bóng 1–5): trạng thái AI.
//  - Đoạn nhỏ (bóng 6–7): báo pin, hoặc đèn điều khiển bằng giọng nói.
// Khi mọi bóng đều tắt, nguồn của dải LED bị cắt qua LED_POWER_GPIO.
class StripLight : public Led {
public:
    explicit StripLight(AdcBatteryMonitor* battery) : battery_(battery) {
        gpio_config_t power_cfg = {};
        power_cfg.pin_bit_mask = 1ULL << LED_POWER_GPIO;
        power_cfg.mode = GPIO_MODE_OUTPUT;
        // Đặt mức trước khi bật chế độ output để LED không chớp lúc khởi động
        SetPower(false);
        ESP_ERROR_CHECK(gpio_config(&power_cfg));

        led_strip_config_t strip_cfg = {};
        strip_cfg.strip_gpio_num = LED_STRIP_GPIO;
        strip_cfg.max_leds = LED_STRIP_COUNT;
        strip_cfg.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
        strip_cfg.led_model = LED_MODEL_WS2812;
        led_strip_rmt_config_t rmt_cfg = {};
        rmt_cfg.resolution_hz = 10 * 1000 * 1000;
        ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &strip_));

        state_since_ = battery_shown_at_ = NowMs();
        RegisterTools();

        esp_timer_create_args_t args = {};
        args.callback = [](void* arg) { static_cast<StripLight*>(arg)->OnTick(); };
        args.arg = this;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "strip_light";
        args.skip_unhandled_events = true;
        ESP_ERROR_CHECK(esp_timer_create(&args, &timer_));
        ESP_ERROR_CHECK(esp_timer_start_periodic(timer_, kFrameMs * 1000));
    }

    void OnStateChanged() override {
        auto state = Application::GetInstance().GetDeviceState();
        std::lock_guard<std::mutex> lock(mutex_);
        // Hàm này còn được gọi khi phát hiện tiếng nói; chỉ tính lại giờ khi đổi trạng thái thật
        if (state != state_) {
            state_ = state;
            state_since_ = NowMs();
        }
    }

private:
    struct Rgb {
        uint8_t r = 0, g = 0, b = 0;
        bool operator==(const Rgb&) const = default;
    };
    using Frame = std::array<Rgb, LED_STRIP_COUNT>;

    enum class Mode { kBattery, kOff, kSolid, kBreathe, kRainbow, kCandle };

    static constexpr int kFrameMs = 40;
    static constexpr int kTailCount = LED_STRIP_COUNT - LED_RING_COUNT;

    AdcBatteryMonitor* battery_;
    led_strip_handle_t strip_ = nullptr;
    esp_timer_handle_t timer_ = nullptr;
    std::mutex mutex_;

    DeviceState state_ = kDeviceStateStarting;
    int64_t state_since_ = 0;
    int64_t battery_shown_at_ = 0;

    Mode mode_ = Mode::kBattery;
    bool whole_strip_ = false;
    Rgb color_{255, 160, 60};
    int brightness_ = 100;
    int candle_level_ = 80;

    Frame sent_{};
    bool powered_ = false;

    static int64_t NowMs() { return esp_timer_get_time() / 1000; }

    static void SetPower(bool on) {
        gpio_set_level(LED_POWER_GPIO, on == LED_POWER_ACTIVE_HIGH ? 1 : 0);
    }

    static Rgb Scale(Rgb c, int percent) {
        return {static_cast<uint8_t>(c.r * percent / 100), static_cast<uint8_t>(c.g * percent / 100),
                static_cast<uint8_t>(c.b * percent / 100)};
    }

    // Đi từ low lên high rồi về low trong một chu kỳ
    static int Wave(int64_t t, int period_ms, int low, int high) {
        int phase = t % period_ms;
        int half = period_ms / 2;
        int up = phase < half ? phase : period_ms - phase;
        return low + (high - low) * up / half;
    }

    static bool Blink(int64_t t, int half_period_ms) { return (t / half_period_ms) % 2 == 0; }

    static Rgb Hue(int hue) {
        hue %= 360;
        uint8_t up = (hue % 120) * 255 / 120;
        uint8_t down = 255 - up;
        if (hue < 120) return {down, up, 0};
        if (hue < 240) return {0, down, up};
        return {up, 0, down};
    }

    static void FillRing(Frame& f, Rgb c) { std::fill_n(f.begin(), LED_RING_COUNT, c); }

    // Một điểm sáng chạy vòng, có đuôi mờ
    static void Comet(Frame& f, Rgb c, int64_t t) {
        static constexpr int kTrail[] = {50, 15, 4};
        int head = (t / 120) % LED_RING_COUNT;
        for (int i = 0; i < 3; i++) {
            f[(head - i + LED_RING_COUNT) % LED_RING_COUNT] = Scale(c, kTrail[i]);
        }
    }

    void RenderRing(Frame& f, int64_t now) {
        int64_t t = now - state_since_;
        switch (state_) {
            case kDeviceStateStarting:
            case kDeviceStateConnecting:
                Comet(f, {0, 0, 255}, t);
                break;
            case kDeviceStateWifiConfiguring:
                if (Blink(t, 400)) FillRing(f, {0, 0, 90});
                break;
            case kDeviceStateIdle:
                if (t < LED_IDLE_TIMEOUT_MS) f[0] = {0, 0, 10};
                break;
            case kDeviceStateListening:
            case kDeviceStateAudioTesting:
                FillRing(f, {0, static_cast<uint8_t>(
                                    Application::GetInstance().IsVoiceDetected() ? 130 : 35), 0});
                break;
            case kDeviceStateSpeaking:
            case kDeviceStateNotifying:
                FillRing(f, Scale({150, 0, 255}, Wave(t, 1600, 10, 50)));
                break;
            case kDeviceStateActivating:
                if (Blink(t, 400)) FillRing(f, {100, 45, 0});
                break;
            case kDeviceStateUpgrading:
                Comet(f, {255, 110, 0}, t);
                break;
            case kDeviceStateFatalError:
                if (Blink(t, 1000)) FillRing(f, {100, 0, 0});
                break;
            default:
                break;
        }
    }

    void RenderBattery(Frame& f, int64_t now) {
        int level = battery_->GetBatteryLevel();
        bool awake = state_ != kDeviceStateIdle || now - state_since_ < LED_IDLE_TIMEOUT_MS ||
                     now - battery_shown_at_ < LED_IDLE_TIMEOUT_MS;
        if (level < BATTERY_LEVEL_LOW) {
            // Đang ngủ: chỉ chớp 200 ms mỗi 5 giây
            if (awake ? Blink(now, 500) : now % 5000 < 200) f[LED_RING_COUNT] = {100, 0, 0};
        } else if (awake) {
            if (level > BATTERY_LEVEL_GOOD) {
                std::fill_n(f.begin() + LED_RING_COUNT, kTailCount, Rgb{0, 30, 0});
            } else {
                f[LED_RING_COUNT] = {40, 22, 0};
            }
        }
    }

    void RenderLight(Frame& f, int64_t now) {
        if (mode_ == Mode::kCandle) {
            int target = 45 + esp_random() % 56;
            candle_level_ += (target - candle_level_) / 3;
        }
        // Vòng tròn chỉ làm đèn khi đang chờ; lúc khác nhường cho trạng thái AI
        bool use_ring = whole_strip_ && state_ == kDeviceStateIdle;
        for (int i = use_ring ? 0 : LED_RING_COUNT; i < LED_STRIP_COUNT; i++) {
            Rgb c = color_;
            int percent = brightness_;
            if (mode_ == Mode::kRainbow) {
                c = Hue(now / 20 + i * 360 / LED_STRIP_COUNT);
            } else if (mode_ == Mode::kBreathe) {
                percent = percent * Wave(now, 4000, 5, 100) / 100;
            } else if (mode_ == Mode::kCandle) {
                c = {255, 100, 15};
                percent = percent * std::clamp(candle_level_ + static_cast<int>(esp_random() % 11) - 5,
                                               0, 100) / 100;
            }
            f[i] = Scale(c, percent);
        }
    }

    // Giữ tổng dòng của dải dưới LED_MAX_CURRENT_MA (mỗi màu 20 mA, mỗi chip 1 mA)
    static void LimitCurrent(Frame& f) {
        int sum = 0;
        for (auto& c : f) sum += c.r + c.g + c.b;
        constexpr int kMaxSum = (LED_MAX_CURRENT_MA - LED_STRIP_COUNT) * 255 / 20;
        if (sum <= kMaxSum) return;
        for (auto& c : f) {
            c.r = c.r * kMaxSum / sum;
            c.g = c.g * kMaxSum / sum;
            c.b = c.b * kMaxSum / sum;
        }
    }

    void OnTick() {
        std::lock_guard<std::mutex> lock(mutex_);
        int64_t now = NowMs();
        Frame frame{};
        RenderRing(frame, now);
        for (auto& c : frame) c = Scale(c, LED_RING_BRIGHTNESS);
        if (mode_ == Mode::kBattery) {
            RenderBattery(frame, now);
        } else if (mode_ != Mode::kOff) {
            RenderLight(frame, now);
        }
        LimitCurrent(frame);

        bool lit = frame != Frame{};
        if (lit && !powered_) {
            // Cấp nguồn trước, gửi màu ở khung sau để chip LED kịp khởi động
            SetPower(true);
            powered_ = true;
            sent_ = {};
            return;
        }
        if (powered_ && frame != sent_) {
            for (int i = 0; i < LED_STRIP_COUNT; i++) {
                led_strip_set_pixel(strip_, i, frame[i].r, frame[i].g, frame[i].b);
            }
            // Gửi lỗi thì giữ sent_ để khung sau thử lại
            if (led_strip_refresh(strip_) == ESP_OK) sent_ = frame;
        }
        if (!lit && powered_) {
            SetPower(false);
            powered_ = false;
        }
    }

    static bool ParseArea(const std::string& area, bool& whole) {
        if (area != "small" && area != "all") return false;
        whole = area == "all";
        return true;
    }

    void RegisterTools() {
        auto& mcp = McpServer::GetInstance();
        const std::string area_help =
            "area: \"small\" = the 2 small lights (default), \"all\" = the whole strip of 7 lights "
            "(use when the user asks for all lights). brightness is a percentage.";

        mcp.AddTool("self.light.set_color",
            "Turn on the device's RGB light with a color. Use when the user asks to turn on the light "
            "or change its color. Convert color names to RGB, e.g. red=(255,0,0), green=(0,255,0), "
            "blue=(0,0,255), purple=(150,0,255), yellow=(255,180,0), white=(255,255,255). " + area_help,
            PropertyList({
                Property("r", kPropertyTypeInteger, 0, 255),
                Property("g", kPropertyTypeInteger, 0, 255),
                Property("b", kPropertyTypeInteger, 0, 255),
                Property("brightness", kPropertyTypeInteger, 100, 1, 100),
                Property("area", kPropertyTypeString, std::string("small")),
            }),
            [this](const PropertyList& p) -> ToolResult {
                bool whole;
                if (!ParseArea(p["area"].value<std::string>(), whole)) {
                    return std::unexpected("area must be small or all");
                }
                std::lock_guard<std::mutex> lock(mutex_);
                color_ = {static_cast<uint8_t>(p["r"].value<int>()),
                          static_cast<uint8_t>(p["g"].value<int>()),
                          static_cast<uint8_t>(p["b"].value<int>())};
                brightness_ = p["brightness"].value<int>();
                whole_strip_ = whole;
                mode_ = Mode::kSolid;
                return ReturnValue(true);
            });

        mcp.AddTool("self.light.set_effect",
            "Play a light effect. effect: \"rainbow\", \"breathe\" (slow fade using the last color set) "
            "or \"candle\" (warm flicker, good as a night light). " + area_help,
            PropertyList({
                Property("effect", kPropertyTypeString),
                Property("brightness", kPropertyTypeInteger, 60, 1, 100),
                Property("area", kPropertyTypeString, std::string("small")),
            }),
            [this](const PropertyList& p) -> ToolResult {
                auto effect = p["effect"].value<std::string>();
                Mode mode;
                if (effect == "rainbow") {
                    mode = Mode::kRainbow;
                } else if (effect == "breathe") {
                    mode = Mode::kBreathe;
                } else if (effect == "candle") {
                    mode = Mode::kCandle;
                } else {
                    return std::unexpected("effect must be rainbow, breathe or candle");
                }
                bool whole;
                if (!ParseArea(p["area"].value<std::string>(), whole)) {
                    return std::unexpected("area must be small or all");
                }
                std::lock_guard<std::mutex> lock(mutex_);
                brightness_ = p["brightness"].value<int>();
                whole_strip_ = whole;
                mode_ = mode;
                return ReturnValue(true);
            });

        mcp.AddTool("self.light.turn_off",
            "Turn off the device's RGB light. The ring still shows the assistant's status.",
            PropertyList(),
            [this](const PropertyList&) -> ToolResult {
                std::lock_guard<std::mutex> lock(mutex_);
                mode_ = Mode::kOff;
                return ReturnValue(true);
            });

        mcp.AddTool("self.light.show_battery",
            "Return the RGB light to battery indicator mode (2 green = good, 1 yellow = medium, "
            "blinking red = low). Use when the user asks to show the battery on the light.",
            PropertyList(),
            [this](const PropertyList&) -> ToolResult {
                std::lock_guard<std::mutex> lock(mutex_);
                mode_ = Mode::kBattery;
                battery_shown_at_ = NowMs();
                return ReturnValue(true);
            });

        mcp.AddTool("self.battery.get_level",
            "Get the current battery level of the device in percent.",
            PropertyList(),
            [this](const PropertyList&) -> ToolResult {
                return ReturnValue(std::string("{\"level\": ") +
                                   std::to_string(battery_->GetBatteryLevel()) + "}");
            });
    }
};

#endif // _STRIP_LIGHT_H_
