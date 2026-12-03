#ifndef _MUSIC_CODEC_H_
#define _MUSIC_CODEC_H_

#include "codecs/no_audio_codec.h"

#include <esp_timer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>

// Độ mạnh của âm trầm, trung, cao (0..1) ở từng thời điểm, để đèn nháy theo.
// Task âm thanh ghi (Feed), timer của đèn đọc (Read).
class AudioLevels {
public:
    struct Bands {
        float low = 0, mid = 0, high = 0;
    };

    explicit AudioLevels(int sample_rate)
        : block_samples_(sample_rate * kBlockMs / 1000),
          low_alpha_(Alpha(200, sample_rate)),
          mid_alpha_(Alpha(2000, sample_rate)),
          // Âm thanh còn phải đi hết bộ đệm DMA mới ra loa
          delay_ms_(AUDIO_CODEC_DMA_DESC_NUM * AUDIO_CODEC_DMA_FRAME_NUM * 1000 / sample_rate) {}

    void Feed(const int16_t* data, int samples) {
        int64_t play_at = esp_timer_get_time() / 1000 + delay_ms_;
        for (int start = 0; start < samples; start += block_samples_) {
            int count = std::min(block_samples_, samples - start);
            float low = 0, mid = 0, high = 0;
            for (int i = start; i < start + count; i++) {
                float x = data[i];
                low_state_ += low_alpha_ * (x - low_state_);
                mid_state_ += mid_alpha_ * (x - mid_state_);
                low += std::fabs(low_state_);
                mid += std::fabs(mid_state_ - low_state_);
                high += std::fabs(x - mid_state_);
            }
            Bands bands;
            bands.low = Normalize(low / count, low_peak_);
            bands.mid = Normalize(mid / count, mid_peak_);
            bands.high = Normalize(high / count, high_peak_);

            std::lock_guard<std::mutex> lock(mutex_);
            ring_[next_] = {play_at, bands};
            next_ = (next_ + 1) % ring_.size();
            play_at += kBlockMs;
        }
    }

    // Lấy mức cao nhất của các đoạn âm phát trong window_ms vừa qua; false nếu loa im
    bool Read(int64_t now_ms, int window_ms, Bands& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        out = {};
        bool playing = false;
        for (auto& e : ring_) {
            if (e.play_at <= now_ms - window_ms || e.play_at > now_ms) continue;
            playing = true;
            out.low = std::max(out.low, e.bands.low);
            out.mid = std::max(out.mid, e.bands.mid);
            out.high = std::max(out.high, e.bands.high);
        }
        return playing;
    }

private:
    struct Entry {
        int64_t play_at = INT64_MIN / 2;
        Bands bands;
    };

    static constexpr int kBlockMs = 20;
    static constexpr float kMinPeak = 150;      // nhỏ hơn mức này coi như im lặng
    static constexpr float kPeakDecay = 0.995f; // khoảng 4 giây để quen với nhạc nhỏ hơn

    const int block_samples_;
    const float low_alpha_, mid_alpha_;
    const int delay_ms_;

    float low_state_ = 0, mid_state_ = 0;
    float low_peak_ = kMinPeak, mid_peak_ = kMinPeak, high_peak_ = kMinPeak;

    std::mutex mutex_;
    std::array<Entry, 32> ring_{};
    size_t next_ = 0;

    static float Alpha(float cutoff_hz, int sample_rate) {
        return 1.0f - std::exp(-2.0f * 3.14159265f * cutoff_hz / sample_rate);
    }

    // So với mức to nhất gần đây, để nhạc to hay nhỏ đèn vẫn nháy rõ
    static float Normalize(float value, float& peak) {
        peak = std::max({value, peak * kPeakDecay, kMinPeak});
        return value / peak;
    }
};

// Loa/mic như NoAudioCodecSimplex, thêm việc đo âm thanh trước khi ra loa
class MusicCodec : public NoAudioCodecSimplex {
public:
    template <typename... Args>
    explicit MusicCodec(AudioLevels& levels, Args... args)
        : NoAudioCodecSimplex(args...), levels_(levels) {}

protected:
    int Write(const int16_t* data, int samples) override {
        levels_.Feed(data, samples);
        return NoAudioCodecSimplex::Write(data, samples);
    }

private:
    AudioLevels& levels_;
};

#endif // _MUSIC_CODEC_H_
