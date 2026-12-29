/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (NACHTEULE) */
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Engine.h"
#include "Preamp.h"
#include "Fx.h"
#include "SwtdMidiLearn.h"
#include "SwtdTuning.h"

/* the parameters (their IDs never change after a release) */
namespace nt {
enum Param { VOICING, DISTANCE, HAMMER, BELL, DECAY, NOISE, SPREAD, COMP, DRIVE, LOW, MID, FREQ, HIGH,
             VRATE, VDEPTH, VWAVE, CRATE, CDEPTH, CMIX, DTIME, DFEED, DMIX, RDECAY, RTONE, RMIX, CLEARLOW, SAG, VOL, NPARAM };
/* how the keys and the player's room are set up: not part of a sound */
juce::String shownAs(int param, float value);      /* a value as the display and the host show it */
inline bool ofTheSound(int p) { return p != VOL && p != SAG; }
struct Def { const char *id, *name; float lo, hi, def, mid; const char *unit; };       /* mid: the value at the knob's middle */
inline const Def DEF[NPARAM] = {
    { "voicing", "VOICING", -1, 1, 0.57f, 0, "" }, { "distance", "DISTANCE", -1, 1, 0.57f, 0, "" }, { "hammer", "HAMMER", -1, 1, 0, 0, "" },
    { "bell", "BELL", 0, 2, 0, 1, "" }, { "decay", "DECAY", 0.3f, 2, 1.3f, 1, "x" }, { "noise", "NOISE", 0, 2, 1, 1, "" }, { "spread", "SPREAD", 0, 1, 0.35f, 0.5f, "" },
    { "comp", "COMP", 0, 1, 0, 0.5f, "" }, { "drive", "DRIVE", 0, 1, 0, 0.5f, "" }, { "low", "LOW", -15, 15, 4, 0, "dB" }, { "mid", "MID", -15, 15, 11, 0, "dB" },
    { "freq", "FREQ", 100, 2000, 1400, 450, "Hz" }, { "high", "HIGH", -15, 15, 7, 0, "dB" },
    { "vrate", "RATE", 0.1f, 20, 1, 2, "Hz" }, { "vdepth", "DEPTH", 0, 1, 0.35f, 0.5f, "" }, { "vwave", "WAVE", 0, 3, 3, 1.5f, "" },
    { "crate", "RATE", 0.05f, 6, 0.45f, 0.8f, "Hz" }, { "cdepth", "DEPTH", 0, 1, 0.5f, 0.5f, "" }, { "cmix", "MIX", 0, 1, 0, 0.5f, "" },
    { "dtime", "TIME", 0.06f, 0.8f, 0.38f, 0.3f, "s" }, { "dfeed", "FEEDBACK", 0, 0.95f, 0.35f, 0.475f, "" }, { "dmix", "MIX", 0, 1, 0, 0.5f, "" },
    { "rdecay", "DECAY", 0.4f, 12, 2.4f, 2.4f, "sec" }, { "rtone", "TONE", 0, 1, 0.45f, 0.5f, "" }, { "rmix", "MIX", 0, 1, 0, 0.5f, "" },
    { "clearlow", "CLEAR LOW", 0, 1, 1, 0.5f, "" },
    { "sag", "SAG", 0, 3, 3, 1.5f, "" },
    { "vol", "VOLUME", -30, 12, 0, -6, "dB" } };
inline const char *const GROUP[NPARAM] = { "tine", "tine", "tine", "tine", "tine", "tine", "output", "preamp", "preamp", "eq", "eq", "eq", "eq", "vibrato", "vibrato", "vibrato",
    "chorus", "chorus", "chorus", "delay", "delay", "delay", "reverb", "reverb", "reverb", "tine", "feel", "output" };
/* sounds to learn from; whatever is not named stands on its start value */
struct Set { int p; float v; };
/* DECAY and NOISE got a new way after 1.0 ("curve" 2 in a project, "format" 2 in a sound) */
constexpr int CURVE = 3;      /* 3: NOISE again, heard over the whole way */
/* the guard holds the sound at 0.7 (-3 dBFS), then this: with VOLUME at 0 nothing leaves above -12 dBFS, with VOLUME at +12 dB nothing above 0 */
constexpr float HEADROOM = 0.2512f / 0.7f;
inline float volumeBefore(float v) { return std::min(DEF[VOL].hi, v <= DEF[VOL].lo ? v : v - 20 * std::log10(HEADROOM)); }      /* an older project stays as loud as it was, as far as the knob goes */
inline float fromBefore(int p, float v, int curve) { return p == DECAY && curve < 2 ? ne::standsAt(ne::decayOf, v, DEF[p].lo, DEF[p].hi) : p == NOISE && curve < 3 ? ne::standsAt(ne::noiseOf, curve < 2 ? v : ne::noiseOf2(v), DEF[p].lo, DEF[p].hi) : v; }
struct Preset { const char *name; std::vector<Set> set; };
inline const std::vector<Preset> &presets()
{
    static const std::vector<Preset> p {
        { "INIT", {} },
        { "VELVET", { { SPREAD, 0.45f }, { VOICING, -0.1f }, { DISTANCE, 0.2f }, { HAMMER, -0.4f }, { DECAY, 1.2f }, { NOISE, 0.8f }, { COMP, 0.25f }, { DRIVE, 0.1f }, { LOW, 4 }, { MID, 5 }, { FREQ, 850 }, { HIGH, -1 }, { VRATE, 0.6f }, { VDEPTH, 0.45f }, { CMIX, 0.3f }, { CRATE, 0.3f }, { RMIX, 0.14f }, { RDECAY, 1.8f } } },
        { "NEON FOG", { { SPREAD, 0.8f }, { VOICING, 0.3f }, { DISTANCE, 0.2f }, { HAMMER, -0.5f }, { DECAY, 1.55f }, { NOISE, 0.68f }, { BELL, 0.25f }, { DRIVE, 0.08f }, { LOW, 1 }, { MID, 5 }, { FREQ, 1150 }, { HIGH, -1 }, { VRATE, 0.18f }, { VDEPTH, 0.6f }, { CMIX, 0.5f }, { CRATE, 0.22f }, { CDEPTH, 0.7f }, { RMIX, 0.5f }, { RDECAY, 6 }, { RTONE, 0.4f }, { DMIX, 0.28f }, { DTIME, 0.52f }, { DFEED, 0.5f } } },
        { "NIGHT SHIFT", { { SPREAD, 0.81f }, { DRIVE, 0.49f }, { FREQ, 800 }, { HIGH, 0 }, { CMIX, 0.37f }, { RDECAY, 6.4f }, { RMIX, 0.45f } } },
        /* new ones only at the end: a project remembers its sound by the number */
        /* warm chords after work: soft tip, round, slow sway */
        { "DIENSTSCHLUSS", { { SPREAD, 0.5f }, { VOICING, 0.15f }, { DISTANCE, 0.3f }, { HAMMER, -0.3f }, { BELL, 0.3f }, { DECAY, 1.35f }, { NOISE, 0.9f }, { COMP, 0.3f }, { LOW, 3 }, { MID, 5 }, { FREQ, 950 }, { HIGH, 2 }, { VRATE, 0.8f }, { VDEPTH, 0.4f }, { CMIX, 0.18f }, { CRATE, 0.35f }, { RMIX, 0.16f }, { RDECAY, 1.6f } } },
        /* a small bar: dry, close, the classic stereo vibrato */
        { "BARHOCKER", { { SPREAD, 0.3f }, { VOICING, 0.35f }, { DISTANCE, 0.45f }, { BELL, 0.45f }, { DECAY, 1.2f }, { NOISE, 1.2f }, { COMP, 0.2f }, { DRIVE, 0.06f }, { LOW, 3 }, { MID, 6 }, { FREQ, 1200 }, { HIGH, 4 }, { VRATE, 4.2f }, { VDEPTH, 0.55f }, { VWAVE, 2 }, { RMIX, 0.12f }, { RDECAY, 0.9f } } },
        /* dub chords: short, dark, the echo carries them on */
        { "NACHTBUS", { { SPREAD, 0.6f }, { VOICING, 0.2f }, { DISTANCE, 0.5f }, { HAMMER, -0.2f }, { BELL, 0.2f }, { DECAY, 0.7f }, { NOISE, 0.7f }, { COMP, 0.4f }, { DRIVE, 0.2f }, { LOW, 0 }, { MID, 6 }, { FREQ, 900 }, { HIGH, 1 }, { VRATE, 0.25f }, { VDEPTH, 0.5f }, { CMIX, 0.3f }, { CRATE, 0.25f }, { DTIME, 0.375f }, { DFEED, 0.62f }, { DMIX, 0.38f }, { RMIX, 0.28f }, { RDECAY, 3.8f }, { RTONE, 0.35f } } },
        /* house stabs: hard tip, bark, no sway */
        { "KELLERKLUB", { { SPREAD, 0.35f }, { VOICING, 0.6f }, { DISTANCE, 0.75f }, { HAMMER, 0.35f }, { BELL, 0.3f }, { DECAY, 0.65f }, { NOISE, 0.9f }, { COMP, 0.45f }, { DRIVE, 0.22f }, { LOW, 2 }, { MID, 5 }, { FREQ, 1300 }, { HIGH, 4 }, { VDEPTH, 0 }, { CMIX, 0.12f }, { RMIX, 0.14f }, { RDECAY, 1.1f }, { RTONE, 0.6f } } },
        /* dusty: like from an old record, the mechanics close to the ear */
        { "HINTERHOF", { { SPREAD, 0.15f }, { VOICING, -0.2f }, { DISTANCE, 0.4f }, { HAMMER, -0.6f }, { DECAY, 1 }, { NOISE, 1.55f }, { COMP, 0.6f }, { DRIVE, 0.3f }, { LOW, 2 }, { MID, 6 }, { FREQ, 1000 }, { HIGH, -4 }, { VRATE, 0.4f }, { VDEPTH, 0.2f }, { CMIX, 0.35f }, { CRATE, 0.9f }, { CDEPTH, 0.75f }, { RMIX, 0.08f }, { RDECAY, 0.7f }, { RTONE, 0.3f } } },
        /* melodies: sings long, a little glass on top */
        { "MITTERNACHTSSOLO", { { SPREAD, 0.4f }, { VOICING, 0.4f }, { DISTANCE, 0.35f }, { BELL, 0.7f }, { DECAY, 1.6f }, { NOISE, 0.7f }, { COMP, 0.45f }, { DRIVE, 0.1f }, { LOW, 1 }, { MID, 7 }, { FREQ, 1300 }, { HIGH, 4 }, { VRATE, 3.2f }, { VDEPTH, 0.3f }, { CMIX, 0.2f }, { DTIME, 0.42f }, { DFEED, 0.4f }, { DMIX, 0.22f }, { RMIX, 0.24f }, { RDECAY, 2.8f }, { RTONE, 0.55f } } },
        /* glassy, wide, eighties */
        { "LEUCHTREKLAME", { { SPREAD, 0.7f }, { VOICING, 0.5f }, { DISTANCE, -0.1f }, { HAMMER, 0.45f }, { BELL, 1.4f }, { DECAY, 1.4f }, { NOISE, 0.4f }, { COMP, 0.4f }, { LOW, 1 }, { MID, 4 }, { FREQ, 1700 }, { HIGH, 6 }, { VDEPTH, 0.15f }, { CMIX, 0.55f }, { CRATE, 0.6f }, { CDEPTH, 0.6f }, { RMIX, 0.22f }, { RDECAY, 2.2f }, { RTONE, 0.7f } } },
        /* reedy and nasal, with a tremble */
        { "IMBISSBUDE", { { SPREAD, 0.1f }, { VOICING, 0.9f }, { DISTANCE, 0.9f }, { HAMMER, 0.2f }, { DECAY, 0.85f }, { NOISE, 1.2f }, { COMP, 0.35f }, { DRIVE, 0.38f }, { LOW, -4 }, { MID, 7 }, { FREQ, 1000 }, { HIGH, 2 }, { VRATE, 5.8f }, { VDEPTH, 0.35f }, { VWAVE, 3 }, { RMIX, 0.1f }, { RDECAY, 0.8f } } },
        /* the way home: pads of tine, far away */
        { "HEIMWEG", { { SPREAD, 0.9f }, { VOICING, 0 }, { DISTANCE, 0.1f }, { HAMMER, -0.7f }, { BELL, 0.5f }, { DECAY, 2 }, { NOISE, 0.4f }, { COMP, 0.5f }, { LOW, 1 }, { MID, 5 }, { FREQ, 1300 }, { HIGH, 0 }, { VRATE, 0.15f }, { VDEPTH, 0.5f }, { CMIX, 0.45f }, { CRATE, 0.2f }, { CDEPTH, 0.8f }, { DTIME, 0.6f }, { DFEED, 0.6f }, { DMIX, 0.25f }, { RMIX, 0.6f }, { RDECAY, 9 }, { RTONE, 0.5f } } },
        /* smoke over an open fire: the fundamental leads, the top stays open, drive and mechanics put a thin haze between the notes of a chord. From VELVET ... */
        { "RAUCHERECKE", { { SPREAD, 0.45f }, { VOICING, -0.52f }, { DISTANCE, 0.45f }, { HAMMER, -0.4f }, { BELL, 0.12f }, { DECAY, 1.2f }, { NOISE, 1.35f }, { COMP, 0.3f }, { DRIVE, 0.1f }, { LOW, -3 }, { MID, 4 }, { FREQ, 820 }, { HIGH, 2 }, { VRATE, 0.6f }, { VDEPTH, 0.45f }, { CMIX, 0.3f }, { CRATE, 0.3f }, { RMIX, 0.14f }, { RDECAY, 1.8f } } },
        /* ... from NIGHT SHIFT ... */
        { "LAGERFEUER", { { SPREAD, 0.81f }, { VOICING, -0.4f }, { DISTANCE, 0.6f }, { BELL, 0.1f }, { NOISE, 1.4f }, { COMP, 0.15f }, { DRIVE, 0.1f }, { LOW, -1 }, { MID, 7 }, { FREQ, 780 }, { HIGH, 2 }, { CMIX, 0.37f }, { RDECAY, 6.4f }, { RMIX, 0.45f } } },
        /* ... from INIT, with less smoke: it keeps its bite. LOW comes down in these, the fundamental brings the body itself ... */
        { "ASCHENBECHER", { { VOICING, -0.3f }, { DISTANCE, 0.5f }, { BELL, 0.2f }, { NOISE, 1.35f }, { COMP, 0.2f }, { DRIVE, 0.1f }, { LOW, -3 }, { MID, 7 }, { FREQ, 1200 }, { HIGH, 5 } } },
        /* ... and from NEON FOG */
        { "DUNSTKREIS", { { SPREAD, 0.8f }, { VOICING, -0.55f }, { DISTANCE, 0.45f }, { HAMMER, -0.5f }, { BELL, 0.2f }, { DECAY, 1.55f }, { NOISE, 1.3f }, { COMP, 0.2f }, { DRIVE, 0.1f }, { LOW, -4 }, { MID, 5 }, { FREQ, 950 }, { HIGH, 3 }, { VRATE, 0.18f }, { VDEPTH, 0.6f }, { CMIX, 0.5f }, { CRATE, 0.22f }, { CDEPTH, 0.7f }, { RMIX, 0.5f }, { RDECAY, 6 }, { RTONE, 0.4f }, { DMIX, 0.28f }, { DTIME, 0.52f }, { DFEED, 0.5f } } } };
    return p;
}
}

class NachteuleProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    swtd::MidiLearn midiLearn;
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    NachteuleProcessor();
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;
    void processBlockBypassed(juce::AudioBuffer<float> &b, juce::MidiBuffer &) override { quiet(); b.clear(); }      /* (a key let go during the bypass would hang afterwards) */
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "NACHTEULE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return (int)nt::presets().size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override { return index >= 0 && index < getNumPrograms() ? nt::presets()[(size_t)index].name : ""; }
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;

    juce::RangedAudioParameter *param(int p) const { return params[p]; }
    float value(int p) const { return raw[p]->load(); }
    float level(int key) const { return shown[key].load(); }
    int strikes(int key) const { return struck[key].load(); }      /* for the panel: how often a hammer hit, and whether the damper is off the tine */
    bool open(int key) const { return lifted[key].load(); }
    float eye(int side) const { return lamp[side].load(); }        /* the vibrato's left and right, 0..1 */
    juce::String userName() const { const juce::ScopedLock l(nameLock); return user; }      /* the player's own sound that is loaded, else empty */
    void setUserName(const juce::String &n) { const juce::ScopedLock l(nameLock); user = n; }
    double uiScale = 0.0;
    std::atomic<int> program { 0 };
    juce::AudioProcessorValueTreeState apvts;
private:
    swtd::Tuning tuning;                                                /* M1CR0 or another MTS-ESP master sets the scale */
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void handle(const juce::MidiMessage &);
    void render(float *l, float *r, int n);
    void controls();
    ne::Engine engine; ne::Preamp pre; ne::Fx fx;
    ne::PreParams now; float vol = 1;
    juce::RangedAudioParameter *params[nt::NPARAM] {};
    std::atomic<float> *raw[nt::NPARAM] {};
    std::atomic<float> shown[ne::SHOWN] {}, lamp[2] {};
    std::atomic<int> struck[ne::SHOWN] {}; std::atomic<bool> lifted[ne::SHOWN] {};
    juce::CriticalSection nameLock; juce::String user;
    /* SAG: the hammer has weight, it arrives later the softer the key is played */
    struct Move { int in = 0, note = 0; float speed = 0, cut = 0; bool on = false; };
    void put(Move); void run(const Move &); void quiet();
    Move moves[256]; int waiting = 0, lag[128] {}; ne::Sag sag;
    int down[128] {}, untilControls = 0;
    float room(int note) const;                                         /* CLEAR LOW: how much a low note gives way */
    std::vector<float> L, R;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NachteuleProcessor)
};
