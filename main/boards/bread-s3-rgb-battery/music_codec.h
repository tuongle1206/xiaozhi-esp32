#ifndef _MUSIC_CODEC_H_
#define _MUSIC_CODEC_H_

#include "codecs/no_audio_codec.h"

#include <esp_timer.h>

#include <algorithm>
#include <array>
#include <atomic>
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

// Độ to của tiếng thu từ mic (0..1), đã trừ tiếng ồn nền, để đèn sáng theo giọng nói.
// Task âm thanh ghi (Feed), timer của đèn đọc (Read).
class MicLevel {
public:
    explicit MicLevel(int sample_rate) : sample_rate_(sample_rate) {}

    void Feed(const int16_t* data, int samples) {
        const int block_samples = sample_rate_ * kBlockMs / 1000;
        float loudest = 0;
        for (int start = 0; start < samples; start += block_samples) {
            int count = std::min(block_samples, samples - start);
            float sum = 0;
            for (int i = start; i < start + count; i++) {
                // Bỏ độ lệch một chiều của mic
                dc_ += kDcAlpha * (data[i] - dc_);
                sum += std::fabs(data[i] - dc_);
            }
            float loud = std::max(sum / count, kMinNoise);
            if (loud < noise_) {
                noise_ += 0.2f * (loud - noise_);
            } else {
                // Tăng chậm, để giọng nói không bị coi là tiếng ồn nền
                noise_ = std::min(loud, noise_ * kNoiseRise);
            }
            float db = 20.0f * std::log10(loud / noise_);
            loudest = std::max(loudest, std::clamp((db - kQuietDb) / (kLoudDb - kQuietDb), 0.0f, 1.0f));
        }
        level_ = loudest;
        updated_at_ = NowMs();
    }

    // 0 nếu mic không còn thu
    float Read() const { return NowMs() - updated_at_ < 200 ? level_.load() : 0.0f; }

private:
    static constexpr int kBlockMs = 20;
    static constexpr float kDcAlpha = 0.01f;
    static constexpr float kMinNoise = 40;      // phòng rất yên tĩnh
    static constexpr float kNoiseRise = 1.005f; // khoảng 2 dB mỗi giây
    static constexpr float kQuietDb = 8;        // chỉ to hơn nền chừng này thì coi như im lặng
    static constexpr float kLoudDb = 30;        // to hơn nền chừng này thì sáng hết mức

    const int sample_rate_;
    float dc_ = 0;
    float noise_ = 60;
    std::atomic<float> level_{0};
    std::atomic<uint32_t> updated_at_{0};

    static uint32_t NowMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }
};

// Loa/mic như NoAudioCodecSimplex, thêm việc đo âm thanh trước khi ra loa và sau khi thu từ mic
class MusicCodec : public NoAudioCodecSimplex {
public:
    template <typename... Args>
    explicit MusicCodec(AudioLevels& levels, MicLevel& mic, Args... args)
        : NoAudioCodecSimplex(args...), levels_(levels), mic_(mic) {}

protected:
    int Write(const int16_t* data, int samples) override {
        levels_.Feed(data, samples);
        return NoAudioCodecSimplex::Write(data, samples);
    }

    int Read(int16_t* dest, int samples) override {
        samples = NoAudioCodecSimplex::Read(dest, samples);
        if (samples > 0) mic_.Feed(dest, samples);
        return samples;
    }

private:
    AudioLevels& levels_;
    MicLevel& mic_;
};

#endif // _MUSIC_CODEC_H_
