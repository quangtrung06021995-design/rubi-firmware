#include <algorithm>
// g++ -O2 -std=c++17 -I overlay/main/display tools/beat_test.cc -o /tmp/beat_test && /tmp/beat_test
// Checks RubiBeat on synthetic music: kick drum at several tempos, with and without noise/bass pad, and non-rhythmic sounds.
#include "rubi_beat.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>

static std::vector<int16_t> kickSong(int rate, double bpm, double secs, double noise, double pad, double kick_amp, double hat) {
    std::vector<int16_t> v((size_t)(rate * secs));
    double period = 60.0 / bpm;
    srand(7);
    for (size_t i = 0; i < v.size(); i++) {
        double t = (double)i / rate;
        double tb = fmod(t, period);
        double x = kick_amp * exp(-tb * 18.0) * sin(2 * M_PI * (60 + 90 * exp(-tb * 40)) * tb);   // kick: pitch drop 150 -> 60 Hz
        double th = fmod(t + period / 2, period);
        x += hat * exp(-th * 60.0) * ((rand() / (double)RAND_MAX) * 2 - 1);                         // off-beat hi-hat (should NOT count)
        x += pad * sin(2 * M_PI * 110 * t);                                                         // steady bass pad
        x += noise * ((rand() / (double)RAND_MAX) * 2 - 1);
        if (x > 32767) x = 32767; if (x < -32768) x = -32768;
        v[i] = (int16_t)x;
    }
    return v;
}

static int count(const std::vector<int16_t>& s, int rate, std::vector<double>* times = nullptr) {
    RubiBeat b; b.Begin(rate);
    int n = 0;
    for (size_t i = 0; i < s.size(); i++) if (b.Push(s[i])) { n++; if (times) times->push_back((double)i / rate); }
    return n;
}

int main() {
    int fails = 0;
    struct Case { const char* name; int rate; double bpm, noise, pad, kick, hat; };
    Case cases[] = {
        {"90 BPM clean",            44100, 90, 0,    0,    14000, 0},
        {"120 BPM clean",           44100, 120, 0,   0,    14000, 0},
        {"120 BPM 22 kHz",          22050, 120, 0,   0,    14000, 0},
        {"120 BPM 16 kHz",          16000, 120, 0,   0,    14000, 0},
        {"128 BPM + hi-hats+noise", 44100, 128, 1500, 0,   12000, 6000},
        {"100 BPM + bass pad",      44100, 100, 800, 3000, 12000, 3000},
        {"150 BPM quiet",           44100, 150, 200, 0,    5000, 0},
    };
    for (auto& c : cases) {
        double secs = 30;
        auto s = kickSong(c.rate, c.bpm, secs, c.noise, c.pad, c.kick, c.hat);
        std::vector<double> t;
        int n = count(s, c.rate, &t);
        double expect = secs * c.bpm / 60.0;
        // beat spacing check: median interval vs beat period
        std::vector<double> d; for (size_t i = 1; i < t.size(); i++) d.push_back(t[i] - t[i - 1]);
        double med = 0; if (!d.empty()) { auto dd = d; std::sort(dd.begin(), dd.end()); med = dd[dd.size() / 2]; }
        // phase: how far after each kick (kicks at multiples of period) the beat is reported
        double period = 60.0 / c.bpm, lag = 0; int lc = 0;
        for (double x : t) { double ph = fmod(x, period); if (ph > period / 2) ph -= period; lag += ph; lc++; }
        lag = lc ? lag / lc : 0;
        bool ok = n >= expect * 0.85 && n <= expect * 1.15 && fabs(med - period) < 0.06;
        printf("%-26s beats=%3d expected~%3.0f median gap=%.3fs (period %.3fs) mean offset=%+.0f ms  %s\n", c.name, n, expect, med, period, lag * 1000, ok ? "OK" : "FAIL");
        if (!ok) fails++;
    }
    // things that must NOT give beats: silence, steady tone, steady noise, a quiet hum
    {
        int rate = 44100;
        std::vector<int16_t> sil(rate * 20, 0);
        std::vector<int16_t> tone(rate * 20), noise(rate * 20), hum(rate * 20);
        srand(3);
        for (size_t i = 0; i < tone.size(); i++) {
            tone[i] = (int16_t)(9000 * sin(2 * M_PI * 100.0 * i / rate));
            noise[i] = (int16_t)(8000 * ((rand() / (double)RAND_MAX) * 2 - 1));
            hum[i] = (int16_t)(200 * sin(2 * M_PI * 60.0 * i / rate));
        }
        struct { const char* n; std::vector<int16_t>* v; int maxb; } z[] = {{"silence", &sil, 0}, {"steady 100 Hz tone", &tone, 1}, {"steady noise", &noise, 3}, {"quiet hum", &hum, 0}};
        for (auto& q : z) {
            int n = count(*q.v, rate);
            bool ok = n <= q.maxb;
            printf("%-26s beats=%3d (max allowed %d)  %s\n", q.n, n, q.maxb, ok ? "OK" : "FAIL");
            if (!ok) fails++;
        }
    }
    // a song that starts quiet and gets loud (intro -> drop) must still work
    {
        int rate = 44100;
        auto a = kickSong(rate, 120, 10, 0, 0, 2500, 0), b = kickSong(rate, 120, 20, 0, 0, 14000, 0);
        a.insert(a.end(), b.begin(), b.end());
        std::vector<double> t; int n = count(a, rate, &t);
        int late = 0; for (double x : t) if (x > 10.0) late++;
        bool ok = late >= 36 && late <= 44;   // 20 s at 120 BPM = 40
        printf("%-26s total=%3d after the drop=%d (expected ~40)  %s\n", "quiet intro, loud drop", n, late, ok ? "OK" : "FAIL");
        if (!ok) fails++;
    }
    printf(fails ? "FAILED: %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
