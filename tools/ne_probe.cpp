/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (NACHTEULE) */
/* Measures the whole plugin (touch curve, SAG, preamp, effects, guard), not only the engine:
     ne_probe keys PRESET SAG VEL...     loudness of every key                       -> key;velocity;LUFS;peak
     ne_probe repeat PRESET SAG          the same key again and again, same velocity -> spread of the level
     ne_probe touch PRESET               loudness over velocity for each SAG
     ne_probe knobs PRESET               every knob at its low end, start and high end: how much is heard of it
     ne_probe presets                    every preset with the same phrase: loudness, peak, guard
     ne_probe attack|width PRESET        a knob in the stroke itself; how wide it gets
     ne_probe demo PRESET FILE.wav phrase|again|scale|bell     to listen to */
#include "../src/PluginProcessor.h"
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <complex>
#include <iostream>
#include <cstdio>
using Buf = std::vector<float>;
static constexpr double SR = 48000;
struct Take { Buf l, r; };

/* K-weighted loudness (BS.1770, 48 kHz), without gating */
static double lufs(const Take &t, double from, double to)
{
    double sum = 0; const int a = (int)(from * SR), b = std::min((int)(to * SR), (int)t.l.size());
    for (const Buf *c : { &t.l, &t.r }) {
        double z1 = 0, z2 = 0, y1 = 0, y2 = 0;
        for (int i = 0; i < b; i++) {
            const double x = (*c)[(size_t)i], u = 1.53512485958697 * x + z1; z1 = -2.69169618940638 * x + 1.69065929318241 * u + z2; z2 = 1.19839281085285 * x - 0.73248077421585 * u;
            const double v = u + y1; y1 = -2 * u + 1.99004745483398 * v + y2; y2 = u - 0.99007225036621 * v;
            if (i >= a) sum += v * v;
        }
    }
    return -0.691 + 10 * std::log10(sum / (b - a) + 1e-12);
}
static double peak(const Take &t) { float p = 0; for (float x : t.l) p = std::max(p, std::fabs(x)); for (float x : t.r) p = std::max(p, std::fabs(x)); return 20 * std::log10(p + 1e-9); }

struct Ev { double at; juce::MidiMessage m; };
static juce::MidiMessage on(int n, int v) { return juce::MidiMessage::noteOn(1, n, (juce::uint8)v); }
static juce::MidiMessage off(int n) { return juce::MidiMessage::noteOff(1, n); }
static Take play(NachteuleProcessor &p, const std::vector<Ev> &ev, double sec, bool fresh = true)
{
    if (fresh) p.prepareToPlay(SR, 64);
    Take t; juce::AudioBuffer<float> b(2, 64); const int n = (int)(sec * SR / 64);
    for (int i = 0; i < n; i++) {
        juce::MidiBuffer m; for (auto &e : ev) { const int s = (int)(e.at * SR) - i * 64; if (s >= 0 && s < 64) m.addEvent(e.m, s); }
        p.processBlock(b, m); t.l.insert(t.l.end(), b.getReadPointer(0), b.getReadPointer(0) + 64); t.r.insert(t.r.end(), b.getReadPointer(1), b.getReadPointer(1) + 64);
    }
    return t;
}
static void set(NachteuleProcessor &p, int q, float v) { p.param(q)->setValueNotifyingHost(p.param(q)->convertTo0to1(v)); }
/* power in third octaves, 40 Hz .. 12 kHz, in dB */
static std::vector<double> bands(const Take &t, double from, double to)
{
    constexpr int O = 15; const int N = 1 << O; juce::dsp::FFT fft(O); std::vector<double> e(26, 1e-12); const int a = (int)(from * SR), len = std::min((int)((to - from) * SR), N);
    for (const Buf *c : { &t.l, &t.r }) {
        std::vector<float> d((size_t)N * 2, 0.0f); for (int i = 0; i < len; i++) d[(size_t)i] = (*c)[(size_t)(a + i)] * (float)(0.5 - 0.5 * std::cos(2 * ne::NE_PI * i / len));
        fft.performFrequencyOnlyForwardTransform(d.data());
        for (int i = 1; i < N / 2; i++) { const double f = i * SR / N; const int k = (int)std::floor(3 * std::log2(f / 40) + 0.5); if (k >= 0 && k < 26) e[(size_t)k] += (double)d[(size_t)i] * d[(size_t)i] / N; }
    }
    for (auto &x : e) x = 10 * std::log10(x); return e;
}
static std::vector<Ev> phrase()
{
    std::vector<Ev> e; double t = 0.1; const int ch[4][5] = { { 41, 56, 60, 63, 67 }, { 46, 56, 62, 65, 72 }, { 39, 55, 58, 62, 65 }, { 44, 55, 60, 63, 70 } };
    for (auto &c : ch) { for (int i = 0; i < 5; i++) { e.push_back({ t + i * 0.012, on(c[i], i == 0 ? 88 : 74 + 3 * i) }); e.push_back({ t + 1.55, off(c[i]) }); }
        int k = 0; for (int n : { c[4] + 12, c[3] + 12, c[2] + 12 }) { e.push_back({ t + 0.8 + 0.25 * k, on(n, 70 + 14 * k) }); e.push_back({ t + 1.0 + 0.25 * k, off(n) }); k++; } t += 1.7; }
    return e;
}
int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::String what = argc > 1 ? argv[1] : ""; NachteuleProcessor p; p.setPlayConfigDetails(0, 2, SR, 64);
    if (argc > 2) p.setCurrentProgram(atoi(argv[2]));
    for (int i = 1; i < argc; i++) { const juce::String t(argv[i]); if (!t.contains("=")) continue; for (int q = 0; q < nt::NPARAM; q++) if (t.upToFirstOccurrenceOf("=", false, false) == nt::DEF[q].id) set(p, q, t.fromFirstOccurrenceOf("=", false, false).getFloatValue()); for (int k = i; k + 1 < argc; k++) argv[k] = argv[k + 1]; argc--; i--; }      /* id=value anywhere: a knob on top of the preset */
    auto sag = [&](int s) { set(p, nt::SAG, (float)s); };
    if (what == "keys") {
        sag(atoi(argv[3])); set(p, nt::VDEPTH, 0);
        for (int a = 4; a < argc; a++) for (int key = 21; key <= 108; key++) { const auto t = play(p, { { 0.05, on(key, atoi(argv[a])) } }, 0.75); printf("%d;%s;%.2f;%.2f\n", key, argv[a], lufs(t, 0.05, 0.75), peak(t)); }
    } else if (what == "repeat") {
        sag(atoi(argv[3])); set(p, nt::VDEPTH, 0);
        for (bool pedal : { false, true }) for (double gap : { 0.137, 0.25, 0.5 }) for (int key : { 36, 48, 60, 72, 84 }) {
            std::vector<Ev> e; if (pedal) e.push_back({ 0.0, juce::MidiMessage::controllerEvent(1, 64, 127) });
            for (int i = 0; i < 16; i++) { e.push_back({ 0.05 + i * gap, on(key, 80) }); e.push_back({ 0.05 + i * gap + gap * 0.8, off(key) }); }
            const auto t = play(p, e, 0.1 + 16 * gap); double lo = 99, hi = -99, first = 0; for (int i = 0; i < 16; i++) { const double v = lufs(t, 0.07 + i * gap, 0.07 + i * gap + 0.1); if (i == 0) first = v; else { lo = std::min(lo, v); hi = std::max(hi, v); } }
            printf("pedal %d gap %.3f key %d: first %.1f, then %.1f .. %.1f (spread %.1f dB)\n", pedal, gap, key, first, lo, hi, hi - lo); }
    } else if (what == "touch") {
        set(p, nt::VDEPTH, 0);
        for (int s = 0; s < 4; s++) { sag(s); for (int key : { 40, 60, 76 }) { printf("sag %d key %d:", s, key); for (int v : { 1, 16, 32, 48, 64, 80, 96, 112, 127 }) { const auto t = play(p, { { 0.05, on(key, v) } }, 0.75); printf(" %.1f", lufs(t, 0.05, 0.75)); } printf("\n"); } }
    } else if (what == "knobs") {
        set(p, nt::VDEPTH, 0); auto base = [&] { p.setCurrentProgram(atoi(argv[2])); set(p, nt::VDEPTH, 0); };
        const std::vector<Ev> e { { 0.05, on(41, 90) }, { 0.05, on(56, 75) }, { 0.05, on(60, 75) }, { 0.05, on(63, 75) }, { 0.05, on(67, 80) }, { 1.05, off(41) }, { 1.05, off(56) }, { 1.05, off(60) }, { 1.05, off(63) }, { 1.05, off(67) } };
        for (int q = 0; q < nt::NPARAM; q++) {
            if (q == nt::VOL) continue;
            base(); if (q >= nt::CRATE && q <= nt::CDEPTH) set(p, nt::CMIX, 0.5f); if (q >= nt::DTIME && q <= nt::DFEED) set(p, nt::DMIX, 0.4f); if (q >= nt::RDECAY && q <= nt::RTONE) set(p, nt::RMIX, 0.4f); if (q == nt::VRATE || q == nt::VWAVE) set(p, nt::VDEPTH, 0.5f);
            const float vs[5] = { nt::DEF[q].lo, 0, 0, 0, nt::DEF[q].hi }; std::vector<std::vector<double>> hit, tail; double lv[5];
            for (int i = 0; i < 5; i++) { if (i == 0 || i == 4) set(p, q, vs[i]); else p.param(q)->setValueNotifyingHost(0.25f * i); const auto t = play(p, e, 2.2); lv[i] = lufs(t, 0.05, 1.05); hit.push_back(bands(t, 0.05, 0.55)); tail.push_back(bands(t, 1.1, 1.75)); }
            auto dif = [&](std::vector<std::vector<double>> &b, int i, int j) { double top = -200, m = 0; for (double x : b[(size_t)j]) top = std::max(top, x); int c = 0; for (size_t k = 0; k < 26; k++) if (std::max(b[(size_t)i][k], b[(size_t)j][k]) > top - 45) { m += std::fabs(b[(size_t)i][k] - b[(size_t)j][k]); c++; } return m / std::max(1, c); };
            printf("%-8s %-9s level %6.1f %6.1f %6.1f %6.1f %6.1f | spectrum change per quarter %4.1f %4.1f %4.1f %4.1f | after release %4.1f\n", nt::GROUP[q], nt::DEF[q].name, lv[0], lv[1], lv[2], lv[3], lv[4], dif(hit, 0, 1), dif(hit, 1, 2), dif(hit, 2, 3), dif(hit, 3, 4), dif(tail, 0, 4)); }
    } else if (what == "attack") {      /* what a knob adds in the first 80 ms, against its low end: level of the difference, and the bands above 1 kHz */
        for (int q : { nt::BELL, nt::HAMMER, nt::NOISE, nt::VOICING, nt::DISTANCE }) for (int v : { 60, 100 }) for (int key : { 40, 55, 67, 79 }) {
            p.setCurrentProgram(atoi(argv[2])); set(p, nt::VDEPTH, 0); set(p, nt::SPREAD, 0); std::vector<Take> t; for (int i = 0; i < 5; i++) { p.param(q)->setValueNotifyingHost(0.25f * i); t.push_back(play(p, { { 0.05, on(key, v) } }, 0.4)); }
            printf("%-9s v%3d key %d: added", nt::DEF[q].name, v, key); const double own = lufs(t[0], 0.05, 0.15);
            for (int i = 1; i < 5; i++) { Take d = t[(size_t)i]; for (size_t k = 0; k < d.l.size(); k++) { d.l[k] -= t[0].l[k]; d.r[k] -= t[0].r[k]; } printf(" %6.1f", lufs(d, 0.05, 0.15) - own); }
            printf(" | above 1 kHz"); for (auto &x : t) { const auto b = bands(x, 0.05, 0.15); double e = 0, a = 0; for (size_t k = 0; k < 26; k++) { const double w = std::pow(10, b[k] / 10); a += w; if (k >= 14) e += w; } printf(" %6.1f", 10 * std::log10(e / a)); } printf("\n"); }
    } else if (what == "width") {
        for (int q : { nt::SPREAD, nt::VDEPTH, nt::CMIX, nt::CDEPTH, nt::RMIX }) { p.setCurrentProgram(atoi(argv[2])); set(p, nt::VDEPTH, 0); if (q == nt::CDEPTH) set(p, nt::CMIX, 0.5f); printf("%-8s %-8s side/mid dB:", nt::GROUP[q], nt::DEF[q].name);
            for (int i = 0; i < 5; i++) { p.param(q)->setValueNotifyingHost(0.25f * i); const auto t = play(p, phrase(), 7.0); double m = 0, s = 0; for (size_t k = 0; k < t.l.size(); k++) { m += std::pow(t.l[k] + t.r[k], 2); s += std::pow(t.l[k] - t.r[k], 2); } printf(" %6.1f", 10 * std::log10(s / m + 1e-12)); } printf("\n"); }
    } else if (what == "presets") { sag(3);
        for (int i = 0; i < p.getNumPrograms(); i++) { p.setCurrentProgram(i); const auto t = play(p, phrase(), 7.2); std::cout << p.getProgramName(i).paddedRight(' ', 16); printf(" %.1f LUFS  peak %.1f dB\n", lufs(t, 0.1, 7.0), peak(t)); }
    } else if (what == "demo" && argc > 4) {      /* PRESET FILE.wav phrase|again|scale|bell: all files equally loud (-20 LUFS) */
        sag(3); const juce::String k(argv[4]); std::vector<Ev> e; double sec = 9;
        if (k == "again") { sec = 15; e.push_back({ 0.0, juce::MidiMessage::controllerEvent(1, 64, 127) }); double t = 0.1; for (int key : { 43, 55, 67 }) { for (int i = 0; i < 12; i++, t += 0.3) { e.push_back({ t, on(key, 80) }); e.push_back({ t + 0.2, off(key) }); } e.push_back({ t, juce::MidiMessage::controllerEvent(1, 64, 0) }); t += 0.8; e.push_back({ t - 0.1, juce::MidiMessage::controllerEvent(1, 64, 127) }); } }
        else if (k == "scale") { sec = 18; double t = 0.1; for (int v : { 45, 80, 115 }) { for (int n : { 41, 44, 46, 48, 51, 53, 56, 58, 60, 63, 65, 68, 70, 72, 75, 77, 80, 82, 84 }) { e.push_back({ t, on(n, v) }); e.push_back({ t + 0.24, off(n) }); t += 0.27; } t += 0.5; } }
        else e = phrase();
        if (k == "bell") set(p, nt::BELL, 2);
        const auto t = play(p, e, sec); juce::AudioBuffer<float> b(2, (int)t.l.size()); b.copyFrom(0, 0, t.l.data(), (int)t.l.size()); b.copyFrom(1, 0, t.r.data(), (int)t.r.size());
        const double g = std::min(-20 - lufs(t, 0, sec), -1 - peak(t)); b.applyGain((float)std::pow(10, g / 20)); std::cout << argv[3] << ": " << juce::String(lufs(t, 0, sec) + g, 1) << " LUFS\n";
        juce::File f(juce::File::getCurrentWorkingDirectory().getChildFile(argv[3])); f.deleteFile(); juce::WavAudioFormat w; std::unique_ptr<juce::AudioFormatWriter> o(w.createWriterFor(new juce::FileOutputStream(f), SR, 2, 24, {}, 0)); if (o != nullptr) o->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    } else if (what == "headroom") {      /* peaks in dBFS: the phrase, a hard chord, ten keys as hard as it goes, each preset; SAG off, the loudest case */
        for (int i = 0; i < p.getNumPrograms(); i++) { p.setCurrentProgram(i); sag(0); std::vector<Ev> c, t; for (int n : { 41, 53, 60, 63, 67 }) c.push_back({ 0.05, on(n, 110) }); for (int n : { 29, 36, 41, 48, 53, 56, 60, 63, 67, 72 }) for (double at : { 0.05, 0.55, 1.05 }) t.push_back({ at, on(n, 127) });
            std::cout << p.getProgramName(i).paddedRight(' ', 18); printf("phrase %6.1f  chord %6.1f  ten keys %6.1f\n", peak(play(p, phrase(), 7.2)), peak(play(p, c, 1.5)), peak(play(p, t, 2))); }
    } else if (what == "note" && argc > 5) {      /* PRESET KEY FILE.wav VEL...: one stroke per velocity, 3 s each, dry and mono, as loud as it comes */
        set(p, nt::VDEPTH, 0); set(p, nt::SPREAD, 0); set(p, nt::CMIX, 0); set(p, nt::DMIX, 0); set(p, nt::RMIX, 0); sag(0); juce::File f(juce::File::getCurrentWorkingDirectory().getChildFile(argv[4])); f.deleteFile(); juce::WavAudioFormat w;
        std::unique_ptr<juce::AudioFormatWriter> o(w.createWriterFor(new juce::FileOutputStream(f), SR, 1, 24, {}, 0)); for (int a = 5; a < argc; a++) { const auto t = play(p, { { 0.0, on(atoi(argv[3]), atoi(argv[a])) } }, 3.0); const float *c[1] = { t.l.data() }; o->writeFromFloatArrays(c, 1, (int)t.l.size()); }
    } else std::cout << "ne_probe keys|repeat|touch|knobs|presets|demo ...\n";
    return 0;
}
