// Rubi: tiny beat detector for music played from the SD card (no ESP-IDF dependencies, so it can be tested on a PC).
//
// Feed it the mono input samples of the song (any sample rate). It low-passes them (kick drum / bass, ~150 Hz),
// measures the loudness every 20 ms and reports a beat when the loudness jumps well above its recent average.
// Sound check on the PC: tools/beat_test.cc
#ifndef RUBI_BEAT_H
#define RUBI_BEAT_H

#include <math.h>
#include <stdint.h>

class RubiBeat {
public:
    // Call once per song (also resets the state).
    void Begin(int sample_rate) {
        rate_ = sample_rate < 8000 ? 8000 : sample_rate;
        win_ = rate_ / 50;                      // 20 ms
        // one-pole low-pass at ~150 Hz
        float rc = 1.0f / (2.0f * 3.14159265f * 150.0f);
        float dt = 1.0f / (float)rate_;
        alpha_ = dt / (rc + dt);
        lp_ = 0; sum_ = 0; n_ = 0;
        avg_ = 0; prev_ = 0; prev2_ = 0;
        since_ms_ = 10000; frames_ = 0;
    }

    // Returns true when this sample completes a 20 ms window that contains a beat.
    // (At most one beat per 300 ms, so up to ~200 BPM.)
    bool Push(int16_t s) {
        lp_ += alpha_ * ((float)s - lp_);
        sum_ += lp_ * lp_;
        if (++n_ < win_) return false;
        float e = sqrtf(sum_ / (float)n_);
        sum_ = 0; n_ = 0;
        since_ms_ += 20;
        frames_++;
        bool beat = false;
        // warm up for ~1 s so the average has settled; silence (e below the floor) never makes a beat
        if (frames_ > 50 && e > kFloor && e > kRatio * avg_ + kFloor * 0.5f &&
            e > kRise * prev_ && since_ms_ >= kMinGapMs) {
            beat = true;
            since_ms_ = 0;
        }
        // the average follows the loudness with a ~1.5 s time constant (it follows slowly upwards so a beat stays a beat)
        float a = frames_ <= 50 ? 0.08f : ((e > avg_) ? 0.010f : 0.030f);   // learn fast during the first second
        avg_ += a * (e - avg_);
        prev2_ = prev_;
        prev_ = e;
        return beat;
    }

    float Level() const { return prev_; }
    float Average() const { return avg_; }

private:
    static constexpr float kFloor = 350.0f;    // low-passed loudness (of 32767) below which nothing counts as a beat
    static constexpr float kRatio = 1.45f;     // a beat is at least 45% louder than the recent average ...
    static constexpr float kRise = 1.15f;      // ... and louder than the window just before it (a sharp attack)
    static constexpr int kMinGapMs = 300;
    int rate_ = 16000, win_ = 320, n_ = 0, since_ms_ = 10000, frames_ = 0;
    float alpha_ = 0.05f, lp_ = 0, sum_ = 0, avg_ = 0, prev_ = 0, prev2_ = 0;
};

#endif  // RUBI_BEAT_H
