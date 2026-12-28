#include "../Source/Engine.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>
using namespace csk;
static int fails = 0;
static void check(bool ok, const char* what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++fails; }
static void run(Engine& e, const Params& p, double seconds, double sr, std::vector<float>& out, int block = 256) {
    std::vector<float> l(block), r(block);
    for (int done = 0; done < int(seconds * sr); done += block) {
        e.render(l.data(), r.data(), block, p);
        for (int i = 0; i < block; ++i) { out.push_back(l[i]); out.push_back(r[i]); }
    }
}
static float peakOf(const std::vector<float>& v, bool& finite) {
    float m = 0; for (float x : v) { finite &= std::isfinite(x); m = std::max(m, std::fabs(x)); } return m;
}
static double power(const std::vector<float>& v, double f, double sr) {
    double re = 0, im = 0; const int n = int(v.size() / 2);
    for (int i = 0; i < n; ++i) { re += v[2*i] * cos(6.283185307 * f * i / sr); im += v[2*i] * sin(6.283185307 * f * i / sr); }
    return re * re + im * im;
}
int main() {
    auto e = std::make_unique<Engine>();
    static std::vector<float> L[numSamples], R[numSamples];   // run from the project folder
    for (int i = 0; i < numSamples; ++i) {
        char path[64]; snprintf(path, sizeof path, "Assets/keys%d.wav", i + 1);
        FILE* f = fopen(path, "rb"); if (!f) { check(false, path); continue; }
        fseek(f, 44, SEEK_SET); short s[2];
        while (fread(s, 2, 2, f) == 2) { L[i].push_back(s[0] / 32768.f); R[i].push_back(s[1] / 32768.f); }
        fclose(f);
        e->setSample(i, { L[i].data(), R[i].data(), int(L[i].size()), 44100.0 });
    }
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
        bool finite = true, audible = true, bounded = true, silent = true;
        for (int pr = 0; pr < numPresets; ++pr) {
            Params p; p.preset = pr; p.reverb = presets[pr].reverb; p.toneDb = presets[pr].tone;
            e->prepare(sr); std::vector<float> a, tail;
            for (int n : { 21, 36, 60, 84, 108 }) e->noteOn(n, 1.0f, p);
            run(*e, p, 0.6, sr, a);
            for (int n : { 21, 36, 60, 84, 108 }) e->noteOff(n, p);
            run(*e, p, 9.0, sr, tail);
            float m = peakOf(a, finite); audible &= m > 0.05f; bounded &= m < 1.0f;
            tail.erase(tail.begin(), tail.end() - int(sr)); silent &= peakOf(tail, finite) < 0.01f;
        }
        printf("-- %.0f Hz\n", sr);
        check(finite, "no NaN/Inf"); check(audible, "all presets audible");
        check(bounded, "peaks below full scale"); check(silent, "tail dies away");
    }
    const double sr = 48000; Params p; p.reverb = 0;
    bool tuned = true;
    for (int note : { 36, 48, 60, 69, 81 }) {
        e->prepare(sr); std::vector<float> a; e->noteOn(note, 0.7f, p); run(*e, p, 1.0, sr, a);
        const double f = 440.0 * pow(2.0, (note - 69) / 12.0);
        double best = 0, bestF = 0;
        for (double c = -40; c <= 40; c += 1) { const double t = f * pow(2.0, c / 1200.0), pw = power(a, t, sr); if (pw > best) { best = pw; bestF = c; } }
        printf("   note %d: %+.0f cents\n", note, bestF); tuned &= std::fabs(bestF) <= 3;
    }
    check(tuned, "fundamentals within 3 cents");
    bool keysTuned = true;
    for (int pr = 6; pr < 12; ++pr) for (int note : { 48, 60, 72 }) {
        Params q = p; q.preset = pr; e->prepare(sr); std::vector<float> a; e->noteOn(note, 0.8f, q); run(*e, q, 1.0, sr, a);
        const double f = 440.0 * pow(2.0, (note - 69) / 12.0); double best = 0, bc = 0;
        for (double c = -40; c <= 40; c += 1) { const double w = power(a, f * pow(2.0, c / 1200.0), sr); if (w > best) { best = w; bc = c; } }
        if (std::fabs(bc) > 12)  /* chorused recordings have a wider pitch */ { printf("   preset %d note %d: %+.0f cents\n", pr, note, bc); keysTuned = false; }
    }
    check(keysTuned, "one-shot pianos in tune at C3, C4, C5");
    {
        e->prepare(sr); std::vector<float> a; e->setPedal(true, p); e->noteOn(60, 0.8f, p); e->noteOff(60, p);
        run(*e, p, 1.0, sr, a); check(e->activeVoices() == 1, "pedal holds note");
        e->setPedal(false, p); run(*e, p, 1.0, sr, a); check(e->activeVoices() == 0, "pedal release stops note");
    }
    {
        e->prepare(sr); std::vector<float> a; p.layer = true; bool finite = true;
        for (int n = 30; n < 100; ++n) e->noteOn(n, 1.0f, p);
        e->setPedal(true, p);
        const auto t0 = std::chrono::steady_clock::now(); run(*e, p, 2.0, sr, a, 64);
        const double used = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 2.0;
        printf("   worst case (48 voices): %.0f%% of one core here\n", used * 100);
        check(peakOf(a, finite) < 1.0f && finite, "voice flood stays bounded");
    }
    // demo file
    e->prepare(sr); Params d; std::vector<float> a;
    const int chords[4][4] = { {45,57,60,64}, {41,57,60,65}, {48,55,60,64}, {43,55,59,62} };
    for (int c = 0; c < 8; ++c) {
        d.preset = (c < 4) ? 0 : 5; d.reverb = presets[d.preset].reverb; d.toneDb = presets[d.preset].tone;
        for (int k = 0; k < 4; ++k) { e->noteOn(chords[c % 4][k], 0.55f + 0.08f * k, d); run(*e, d, 0.22, sr, a); }
        run(*e, d, 0.7, sr, a);
        for (int k = 0; k < 4; ++k) e->noteOff(chords[c % 4][k], d);
    }
    run(*e, d, 2.0, sr, a);
    if (FILE* f = fopen("demo.raw", "wb")) { fwrite(a.data(), 4, a.size(), f); fclose(f); }
    e->prepare(sr); std::vector<float> k;
    for (int pr = 6; pr < numPresets; ++pr) {
        Params q; q.preset = pr; q.reverb = presets[pr].reverb; q.releaseMs = presets[pr].release;
        for (int n : { 60, 63, 67, 72 }) { e->noteOn(n, 0.85f, q); run(*e, q, 0.3, sr, k); e->noteOff(n, q); }
        run(*e, q, 0.8, sr, k);
    }
    if (FILE* f = fopen("demo_keys.raw", "wb")) { fwrite(k.data(), 4, k.size(), f); fclose(f); }
    printf("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
