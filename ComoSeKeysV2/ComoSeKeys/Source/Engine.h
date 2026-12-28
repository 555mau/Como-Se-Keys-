#pragma once
// Pure C++ piano engine (no JUCE) so it can be tested offline. Additive / modal model:
// stiff-string partials, hammer position and velocity brightness, unison strings, damper, pedal.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace csk {

struct Preset { const char* name; float bright, slope, detune, decay, hammer, stiff; bool tine;
                float tone, reverb, release; int sample = -1; float root = 60.0f; };
struct Sample { const float* l = nullptr; const float* r = nullptr; int length = 0; double rate = 44100.0; };
constexpr int numSamples = 7;
constexpr int numPresets = 13;
inline const Preset presets[numPresets] = {
    //  name           bright slope cents decay hammer stiff tine   tone reverb release
    { "Grand Piano",   1.00f, 0.95f, 1.1f, 1.00f, 1.0f, 1.0f, false,  0.f, 24.f, 320.f },
    { "Bright Grand",  1.90f, 0.75f, 1.3f, 1.00f, 1.3f, 1.0f, false,  2.f, 20.f, 280.f },
    { "Felt Piano",    0.42f, 1.30f, 0.9f, 0.70f, 1.8f, 0.8f, false, -2.f, 32.f, 450.f },
    { "Honky Tonk",    1.35f, 0.90f, 9.0f, 0.75f, 1.2f, 1.3f, false,  1.f, 16.f, 250.f },
    { "Tine Keys",     1.00f, 1.00f, 2.5f, 0.80f, 0.3f, 0.0f, true,   0.f, 28.f, 260.f },
    { "Dread Grand",   0.75f, 0.85f, 2.2f, 1.45f, 1.1f, 2.0f, false, -3.f, 48.f, 900.f },
    { "Dice Keys 1", 1, 1, 0, 1, 0, 0, false, 0.f, 22.f, 350.f, 0, 60.06f },
    { "Dice Keys 2", 1, 1, 0, 1, 0, 0, false, 0.f, 24.f, 350.f, 1, 60.06f },
    { "Dice Keys 3", 1, 1, 0, 1, 0, 0, false, 0.f, 18.f, 300.f, 2, 59.96f },
    { "Dice Keys 4", 1, 1, 0, 1, 0, 0, false, 0.f, 26.f, 400.f, 3, 59.96f },
    { "Dice Keys 5", 1, 1, 0, 1, 0, 0, false, 0.f, 28.f, 420.f, 4, 59.91f },
    { "Dice Keys 6", 1, 1, 0, 1, 0, 0, false, 0.f, 26.f, 420.f, 5, 59.99f },
    { "Dice Chord", 1, 1, 0, 1, 0, 0, false, 0.f, 20.f, 300.f, 6, 55.29f },
};

struct Params { float toneDb = 0, reverb = 24, attackMs = 5, releaseMs = 320, volumeDb = 0, width = 1;
                int preset = 0, velCurve = 1; bool layer = false; };

class Reverb {
    struct Line { float buf[8192] = {}; int len = 1000, pos = 0; float store = 0; };
    Line comb[2][8], ap[2][4];
public:
    void prepare(double sr) {
        const int c[8] = {1116,1188,1277,1356,1422,1491,1557,1617}, a[4] = {556,441,341,225};
        const double k = sr / 44100.0;
        for (int ch = 0; ch < 2; ++ch) {
            for (int i = 0; i < 8; ++i) { comb[ch][i] = {}; comb[ch][i].len = std::min(8191, int((c[i] + ch * 23) * k)); }
            for (int i = 0; i < 4; ++i) { ap[ch][i] = {}; ap[ch][i].len = std::min(8191, int((a[i] + ch * 23) * k)); }
        }
    }
    void process(float in, float& l, float& r) {
        float out[2] = {0, 0};
        for (int ch = 0; ch < 2; ++ch) {
            for (auto& d : comb[ch]) {
                const float y = d.buf[d.pos];
                d.store = y * 0.7f + d.store * 0.3f;
                d.buf[d.pos] = in * 0.015f + d.store * 0.84f + 1.0e-20f;
                if (++d.pos >= d.len) d.pos = 0;
                out[ch] += y;
            }
            for (auto& d : ap[ch]) {
                const float y = d.buf[d.pos], x = out[ch];
                d.buf[d.pos] = x + y * 0.5f;
                if (++d.pos >= d.len) d.pos = 0;
                out[ch] = y - x;
            }
        }
        l = out[0]; r = out[1];
    }
};

class Engine {
    static constexpr int maxVoices = 48, maxModes = 56;
    struct Mode { double c1, c2, y1, y2; float l, r; };
    struct Voice {
        bool active = false, keyDown = false, released = false, damped = true;
        int note = 0, source = 0, numModes = 0; std::uint64_t age = 0;
        float attack = 0, attackStep = 1, damp = 1, dampStep = 1, noise = 0, noiseDecay = 0, noiseLp = 0,
              noiseCoef = 0, level = 1;
        Mode modes[maxModes];
        int sample = -1; double pos = 0, step = 1; float amp = 0, width = 1, lpL = 0, lpR = 0, lpCoef = 1;
    };
    Voice voices[maxVoices];
    Reverb reverb;
    Sample samples[numSamples];
    double sr = 44100;
    std::uint64_t counter = 0;
    std::uint32_t seed = 22222;
    bool pedal = false;
    float lp[2] = {0, 0}, gain = 0;

    float rnd() { seed = seed * 196314165u + 907633515u; return float(seed) * (2.0f / 4294967295.0f) - 1.0f; }

    void addMode(Voice& v, double freq, float amp, double t60, float pan) {
        if (v.numModes >= maxModes || freq > sr * 0.45 || amp < 1.0e-5f) return;
        const double w = 6.283185307179586 * freq / sr, rr = std::exp(-6.9078 / (t60 * sr));
        auto& m = v.modes[v.numModes++];
        m.c1 = 2.0 * rr * std::cos(w); m.c2 = rr * rr;
        m.y1 = amp * std::sin(-w) / rr; m.y2 = amp * std::sin(-2.0 * w) / (rr * rr);
        m.l = std::sqrt(0.5f * (1.0f - pan)); m.r = std::sqrt(0.5f * (1.0f + pan));
    }

    void start(int note, float velocity, const Params& p, float scale, int source) {
        Voice* v = nullptr;
        for (auto& x : voices) if (!x.active) { v = &x; break; }
        if (v == nullptr)  // steal: released voices first, then the oldest
            for (auto& x : voices)
                if (v == nullptr || (x.released && !v->released) || (x.released == v->released && x.age < v->age)) v = &x;

        const Preset& pr = presets[std::clamp(p.preset, 0, numPresets - 1)];
        float vel = std::clamp(velocity, 0.01f, 1.0f);
        if (p.velCurve == 0) vel = std::pow(vel, 0.6f); else if (p.velCurve == 2) vel = std::pow(vel, 1.7f);

        v->active = true; v->keyDown = true; v->released = false; v->note = note; v->source = source;
        v->numModes = 0; v->age = ++counter;
        v->attack = 0; v->attackStep = float(1.0 / std::max(8.0, p.attackMs * 0.001 * sr));
        v->damp = 1; v->dampStep = 1; v->level = 1;

        const double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0);
        const double base = std::clamp(9.0 * std::pow(2.0, -(note - 48) / 22.0), 0.6, 18.0) * pr.decay;
        const float amp = 0.20f * std::pow(vel, 1.4f) * scale;
        const float pan = std::clamp((note - 64) / 64.0f, -0.6f, 0.6f) * p.width;

        v->sample = pr.sample;
        if (pr.sample >= 0) {   // one-shot instrument: repitch the recording, soft hits are darker
            const Sample& s = samples[pr.sample];
            v->pos = 0; v->step = std::pow(2.0, (note - pr.root) / 12.0) * s.rate / sr;
            v->amp = 0.55f * std::pow(vel, 1.4f) * scale; v->width = p.width; v->lpL = v->lpR = 0;
            v->lpCoef = float(1.0 - std::exp(-6.2831853 * std::min(900.0 + 15000.0 * vel * vel, sr * 0.45) / sr));
            v->noise = 0; v->damped = true;
            return;
        }
        v->damped = note < 90;
        if (pr.tine) {
            addMode(*v, f0, amp * 1.5f, base, pan - 0.1f * p.width);
            addMode(*v, f0 * std::pow(2.0, pr.detune / 1200.0), amp * 0.5f, base * 0.8, pan + 0.1f * p.width);
            addMode(*v, f0 * 2.0, amp * 0.55f * vel, base * 0.35, pan);
            addMode(*v, f0 * 3.0, amp * 0.25f * vel, base * 0.2, pan);
            addMode(*v, f0 * 7.11, amp * 0.45f * vel * vel, 0.35, pan);
        } else {
            const double B = 0.00009 * pr.stiff * std::pow(2.0, (note - 39) / 13.0);
            const double cutoff = (500.0 + 5200.0 * vel * vel + f0 * 2.0) * pr.bright;
            for (int n = 1; n <= 40; ++n) {
                const double f = n * f0 * std::sqrt((1.0 + B * n * n) / (1.0 + B));
                if (f > sr * 0.45 || f > 14000.0) break;
                const float strike = 0.12f + std::fabs(float(std::sin(3.14159265 * n * 0.122)));
                const float a = amp * strike * std::pow(float(n), -pr.slope)
                                * float(1.0 / (1.0 + std::pow(f / cutoff, 2.0)));
                const double t60 = base / (1.0 + 0.16 * (n - 1) + f / 5000.0);
                if (n <= 16) {  // two strings: fast prompt sound plus slow, slightly detuned aftersound
                    addMode(*v, f, a * 0.75f, t60 * 0.55, pan - 0.12f * p.width);
                    addMode(*v, f * std::pow(2.0, pr.detune / 1200.0), a * 0.45f, t60 * 1.35, pan + 0.12f * p.width);
                } else addMode(*v, f, a, t60, pan);
            }
        }
        v->noise = amp * 0.55f * pr.hammer * vel;
        v->noiseDecay = float(std::exp(-1.0 / (0.006 * sr)));
        v->noiseCoef = float(1.0 - std::exp(-6.2831853 * std::min(f0 * 5.0, 5000.0) / sr));
        v->noiseLp = 0;
    }

    void release(Voice& v, const Params& p) {
        if (v.released) return;
        v.released = true;
        if (v.damped)  // the top strings of a real piano have no dampers
            v.dampStep = float(std::exp(-6.9078 / (std::max(20.0f, p.releaseMs) * 0.001 * sr)));
    }

public:
    void prepare(double sampleRate) { sr = sampleRate; reverb.prepare(sr); reset(); }
    void reset() { for (auto& v : voices) v.active = false; pedal = false; lp[0] = lp[1] = 0; gain = 0; }

    // The caller owns the audio; it must outlive the engine.
    void setSample(int i, const Sample& s) { samples[i] = s; }

    void noteOn(int note, float velocity, const Params& p) {
        for (auto& v : voices)
            if (v.active && v.source == note && !v.released) { v.keyDown = false; release(v, p); }
        start(note, velocity, p, 1.0f, note);
        if (p.layer && note + 12 < 128) start(note + 12, velocity * 0.8f, p, 0.4f, note);
    }
    void noteOff(int note, const Params& p) {
        for (auto& v : voices)
            if (v.active && v.source == note && v.keyDown) { v.keyDown = false; if (!pedal) release(v, p); }
    }
    void setPedal(bool down, const Params& p) {
        pedal = down;
        if (!down) for (auto& v : voices) if (v.active && !v.keyDown) release(v, p);
    }
    int activeVoices() const { int n = 0; for (auto& v : voices) n += v.active; return n; }

    // Overwrites left/right with n samples.
    void render(float* left, float* right, int n, const Params& p) {
        std::fill(left, left + n, 0.0f); std::fill(right, right + n, 0.0f);
        for (auto& v : voices) {
            if (!v.active) continue;
            float peak = 0;
            for (int i = 0; i < n; ++i) {
                float l = 0, r = 0;
                if (v.sample >= 0) {
                    const Sample& s = samples[v.sample];
                    const int k = int(v.pos);
                    if (s.l == nullptr || k >= s.length - 2) { v.active = false; break; }
                    const float t = float(v.pos - k);
                    auto at = [k, t](const float* d) {   // 4-point Hermite interpolation
                        const float a = d[k > 0 ? k - 1 : 0], b = d[k], c = d[k + 1], e = d[k + 2];
                        return b + 0.5f * t * (c - a + t * (2*a - 5*b + 4*c - e + t * (3*(b - c) + e - a)));
                    };
                    v.lpL += v.lpCoef * (at(s.l) - v.lpL); v.lpR += v.lpCoef * (at(s.r) - v.lpR);
                    const float mid = 0.5f * (v.lpL + v.lpR), side = 0.5f * (v.lpL - v.lpR) * v.width;
                    l = (mid + side) * v.amp; r = (mid - side) * v.amp;
                    v.pos += v.step;
                } else for (int k = 0; k < v.numModes; ++k) {
                    auto& m = v.modes[k];
                    const double y = m.c1 * m.y1 - m.c2 * m.y2;
                    m.y2 = m.y1; m.y1 = y;
                    l += float(y) * m.l; r += float(y) * m.r;
                }
                if (v.noise > 1.0e-6f) {
                    v.noiseLp += v.noiseCoef * (rnd() - v.noiseLp);
                    const float h = v.noiseLp * v.noise; v.noise *= v.noiseDecay; l += h; r += h;
                }
                v.attack = std::min(1.0f, v.attack + v.attackStep);
                v.damp *= v.dampStep;
                const float e = v.attack * v.damp;
                l *= e; r *= e;
                left[i] += l; right[i] += r;
                peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
            }
            v.level = peak;
            if (v.damp < 1.0e-4f || (v.sample < 0 && v.attack >= 1.0f && n > 16 && peak < 2.0e-5f)) v.active = false;
        }
        // tone tilt around 1.2 kHz, reverb, volume, soft safety limiter
        const float a = float(1.0 - std::exp(-6.2831853 * 1200.0 / sr));
        const float hi = std::pow(10.0f, p.toneDb / 20.0f);
        const float wet = p.reverb * 0.01f;
        const float target = std::pow(10.0f, p.volumeDb / 20.0f);
        for (int i = 0; i < n; ++i) {
            float* s[2] = { &left[i], &right[i] };
            for (int c = 0; c < 2; ++c) { lp[c] += a * (*s[c] - lp[c]); *s[c] = lp[c] + (*s[c] - lp[c]) * hi; }
            float wl, wr; reverb.process(left[i] + right[i], wl, wr);
            gain += 0.002f * (target - gain);
            float l = left[i] + wl * wet * 1.6f, r = right[i] + wr * wet * 1.6f;
            if (p.width <= 0.0f) l = r = 0.5f * (l + r);
            for (float* x : { &l, &r }) {
                *x *= gain;
                const float m = std::fabs(*x);
                if (m > 0.8f) *x = std::copysign(0.8f + 0.19f * std::tanh((m - 0.8f) / 0.19f), *x);
            }
            left[i] = l; right[i] = r;
        }
    }
};
} // namespace csk
