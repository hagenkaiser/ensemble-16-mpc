// Ensemble 16 - 16-oscillator additive / phase-distortion / wavefolding / cross-FM synth
// for Akai MPC standalone & desktop, by Tronje.
//
// DSP core: 4ms Ensemble Oscillator by Matthias Puech and Dan Green
// (BSD 2-Clause License, Copyright (c) 2020 - see src/enosc/LICENSE-4ms-enosc.txt).
//
// Signal flow per voice (up to 4 voices, capped by "Voices" param):
//   16 interconnected sine oscillators quantized to one of 30 factory scales
//   -> Twist (phase distortion: Ramp/Feedback, Pulsar, Crush)
//   -> Warp (wavefolder: Fold, Chebyshev, Segment)
//   -> Cross FM (Up, All, Down) + Freeze + Stereo Split (Alt, Lo/Hi, Low/Rest)
//   -> Soft-clip Output Drive
//   -> Stereo SVF Lowpass + 1-pole Highpass
//   -> Amp ADSR * velocity sensitivity
// Summed stereo voices -> smoothed master Volume (Param 0) -> gentle soft-limiter.
//
// Fixed MPE destinations (when MPE is enabled on the track / MPE page):
//   * Per-note Pitch Bend -> voice pitch
//   * Press (channel pressure) -> +Warp, +Cross FM, +LP Cutoff
//   * Slide (CC74, bipolar around 64) -> +-Twist, +-Spread
//
// Parameter order is permanent once projects exist. Append new parameters at the end.

#include "mpc_plugin.h"
#include "dsp/math.h"
#include "dsp/svf.h"
#include "dsp/adsr.h"
#include "dsp/lfo.h"
#include "dsp/smoother.h"
#include "dsp/voice.h"
#include "dsp/tempo.h"
#include "dsp/mpe.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wall"
#pragma clang diagnostic ignored "-Wextra"
#pragma clang diagnostic ignored "-Wsign-compare"
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wdeprecated-literal-operator"
#pragma clang diagnostic ignored "-Wimplicit-const-int-float-conversion"
#pragma clang diagnostic ignored "-Wshift-negative-value"
#include "enosc/polyptic_oscillator.hh"
#pragma clang diagnostic pop

#include <cmath>
#include <cstdio>
#include <memory>

namespace {

using namespace mpc::dsp;

constexpr int kMaxVoices = 4;
constexpr int kEnOscBlock = kBlockSize; // 8 samples (matches 4ms/enosc)
constexpr float kTwoPi = 6.283185307179586f;

// Permanent parameter indices (MUST match addParam() order in Ensemble16()).
// Parameter 0 is nudged by the host on every prepare — keep it harmless (Volume).
enum ParamIndex
{
    // Page 1: ENOSC (16 controls)
    kVolume = 0,     // dB (-40..6), harmless on host nudge
    kPitch,          // st (-36..36)
    kRoot,           // st (-36..36)
    kScale,          // choice 0..9 (shows bank-specific scale name via formatValue)
    kBank,           // choice: 12TET / Oct. / Free
    kSpread,         // 0..100 %
    kBalance,        // -100..100 %
    kDetune,         // 0..100 %
    kFreeze,         // bool
    kTwist,          // 0..100 %
    kWarp,           // 0..100 %
    kTwistMode,      // choice: Ramp / Pulsar / Crush
    kWarpMode,       // choice: Fold / Cheb / Seg
    kCrossFm,        // 0..100 %
    kFmMode,         // choice: Up / All / Down
    kDrone,          // bool (Keys / Drone)

    // Page 2: SHIFT (12 controls)
    kNumOscs,        // int 1..16
    kStereoMode,     // choice: Alt / Lo/Hi / Low/Rest
    kCrossfade,      // 0..100 %
    kRootTrack,      // choice: MIDI / Fixed
    kFreezeMode,     // choice: Alt / Lo/Hi / Low/Rest
    kFineTune,       // -100..100 ct
    kOctave,         // int -2..2
    kOutDrive,       // 0..100 %
    kVoices,         // choice: Mono / 2 / 4
    kGlide,          // 0..500 ms
    kVelAmp,         // 0..100 %
    kVelWarp,        // 0..100 %

    // Page 3: ENV (16 controls)
    kAmpAtk,         // ms (log)
    kAmpDec,         // ms (log)
    kAmpSus,         // 0..100 %
    kAmpRel,         // ms (log)
    kModAtk,         // ms (log)
    kModDec,         // ms (log)
    kModSus,         // 0..100 %
    kModRel,         // ms (log)
    kEnvSpread,      // -100..100 %
    kEnvTwist,       // -100..100 %
    kEnvWarp,        // -100..100 %
    kEnvFm,          // -100..100 %
    kLpCutoff,       // Hz (log)
    kLpReso,         // 0..100 %
    kEnvCutoff,      // -100..100 %
    kHpCut,          // Hz (log)

    // Page 4: MOD (16 controls)
    kLfo1Rate,       // Hz (log)
    kLfo1Div,        // choice (divisionNames)
    kLfo1Shape,      // choice: Sine / Tri / S&H / Rnd
    kLfo1Sync,       // bool: Free / Sync
    kLfo1Dest,       // choice: Off / Spread / Balance / Twist / Warp / Cross FM / Pitch / Cutoff
    kLfo1Depth,      // -100..100 %
    kLfo1Retrig,     // bool
    kLfo1Fade,       // 0..3000 ms
    kLfo2Rate,       // Hz (log)
    kLfo2Div,        // choice (divisionNames)
    kLfo2Shape,      // choice: Sine / Tri / S&H / Rnd
    kLfo2Sync,       // bool: Free / Sync
    kLfo2Dest,       // choice: Off / Spread / Balance / Twist / Warp / Cross FM / Pitch / Cutoff
    kLfo2Depth,      // -100..100 %
    kLfo2Retrig,     // bool
    kLfo2Fade,       // 0..3000 ms

    kNumParams
};

// Bank-specific display names matching 4ms/enosc src/quantizer.hh default_scales_.
static const char* const kScaleNames[3][10] = {
    // 12TET
    {
        "1: Octave",   "2: Oct+5th",  "3: Maj Triad", "4: Min Triad", "5: Min 7/4",
        "6: Sus/Min7", "7: Phrygian", "8: Fifths",    "9: Min4/5",    "10: Chrom."
    },
    // Oct.
    {
        "1: Harm 2-3", "2: Harm 4-7", "3: Harm 8-15", "4: Odd Harm",  "5: Pyth 4th",
        "6: Pyth 5nt", "7: Just 5nt", "8: Just 7th",  "9: 5-TET",     "10: 7-TET"
    },
    // Free
    {
        "1: 5th Sprl", "2: WholeTone", "3: MLT #2",   "4: MLT #3",    "5: MLT #4",
        "6: Bohlen-P", "7: BP Major",  "8: BP Minor", "9: Carlos A",  "10: Carlos B"
    }
};

// One-time initialization of 4ms/enosc lookup tables (trivial static arrays, no destructor crash).
void ensureEnOscTables()
{
    static const bool initialized = [] {
        Math m;
        DynamicData d;
        (void)m;
        (void)d;
        return true;
    }();
    (void)initialized;
}

// Simple 1-pole highpass filter for post-osc rumble cleanup.
struct OnePoleHP
{
    float a = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    void setCutoff(float hz, float sr)
    {
        hz = mpc::clamp(hz, 5.0f, sr * 0.4f);
        a = std::exp(-kTwoPi * hz / sr);
    }
    void reset() { x1 = y1 = 0.0f; }
    float process(float x)
    {
        const float y = a * (y1 + x - x1);
        x1 = x;
        y1 = y;
        return y;
    }
};

// Smooth random LFO (S&H with interpolation) + standard shapes.
struct ModLFO
{
    LFO core;
    float sr = 48000.0f;
    float fadeLevel = 1.0f;
    float fadeInc = 1.0f;
    float rndPrev = 0.0f, rndNext = 0.0f, rndPhase = 0.0f;
    Xorshift32 rng{0x5A17BEEFu};

    void setSampleRate(double sampleRate)
    {
        sr = (float)sampleRate;
        core.setSampleRate(sampleRate);
    }

    void reset(bool retrigger, float fadeMs)
    {
        if (retrigger)
        {
            core.reset(0.0f);
            rndPhase = 0.0f;
        }
        if (fadeMs <= 1.0f)
        {
            fadeLevel = 1.0f;
            fadeInc = 1.0f;
        }
        else
        {
            fadeLevel = 0.0f;
            fadeInc = 1.0f / std::fmax(1.0f, fadeMs * 0.001f * sr);
        }
    }

    void configure(int shapeIdx, bool sync, float rateHz, int divIdx, const mpc::Transport& tr)
    {
        float hz = rateHz;
        if (sync)
        {
            const float beats = divisionBeats(divIdx);
            const double bpm = tr.bpm > 10.0 ? tr.bpm : 120.0;
            hz = beatsToHz(beats, bpm);
            core.setTempoSync(bpm, beats);
            if (tr.playing) core.syncToPpq(tr.ppqPos);
        }
        else
        {
            core.setFrequency(rateHz);
        }
        // Shape map: 0=Sine, 1=Tri, 2=S&H, 3=Rnd
        if (shapeIdx == 0) core.setShape(LFO::Shape::Sine);
        else if (shapeIdx == 1) core.setShape(LFO::Shape::Triangle);
        else if (shapeIdx == 2) core.setShape(LFO::Shape::SampleHold);
        rndRate = mpc::clamp(hz / sr, 0.0f, 0.4f);
    }

    float rndRate = 0.0001f;

    float process(int shapeIdx)
    {
        float val = 0.0f;
        if (shapeIdx == 3)
        {
            rndPhase += rndRate;
            if (rndPhase >= 1.0f)
            {
                rndPhase -= 1.0f;
                rndPrev = rndNext;
                rndNext = rng.nextBipolar();
            }
            const float t = rndPhase * rndPhase * (3.0f - 2.0f * rndPhase);
            val = rndPrev + (rndNext - rndPrev) * t;
        }
        else
        {
            val = core.process();
        }
        if (fadeLevel < 1.0f)
        {
            fadeLevel += fadeInc;
            if (fadeLevel > 1.0f) fadeLevel = 1.0f;
        }
        return val * fadeLevel;
    }

    void skip(int shapeIdx, int n)
    {
        for (int i = 0; i < n; ++i) (void)process(shapeIdx);
    }
};

// Map 0..1 UI controls onto the exact 4ms/enosc hardware curves (from enosc/src/control.hh).
static inline float enoscDetune(float norm)
{
    const float d = norm * norm;
    return d * d * (10.0f / (float)kMaxNumOsc);
}

static inline float enoscBalance(float bi) // bi in -1..1
{
    float b = bi * bi * bi; // cubic
    b *= 4.0f;              // -4..4
    return std::exp2(b);    // 0.0625..16
}

static inline float enoscTwist(TwistMode mode, float norm)
{
    norm = mpc::clamp(norm, 0.0f, 1.0f);
    if (norm < 0.005f) norm = 0.0f;
    if (mode == FEEDBACK) return norm * norm * 0.7f;
    if (mode == PULSAR)   return std::exp2(norm * norm * 6.0f); // 1..64
    return norm * norm * 0.5f; // CRUSH
}

static inline float enoscWarp(WarpMode mode, float norm)
{
    norm = mpc::clamp(norm, 0.0f, 1.0f);
    if (norm < 0.005f) norm = 0.0f;
    if (mode == FOLD) return norm * norm * 0.9f + 0.004f;
    return norm;
}

static inline float enoscModulation(ModulationMode mode, float norm, int numOsc)
{
    norm = mpc::clamp(norm, 0.0f, 1.0f);
    if (norm < 0.005f) norm = 0.0f;
    float m = norm * (6.0f / (float)std::max(1, numOsc));
    if (mode == ONE)      m *= 6.0f;
    else if (mode == TWO) m *= 0.9f;
    else                  m *= 4.0f;
    return m;
}

static inline float enoscSpread(float norm)
{
    return mpc::clamp(norm, 0.0f, 1.0f) * (10.0f / (float)kMaxNumOsc) * 12.0f;
}

static inline float enoscCrossfade(float norm)
{
    const float c = mpc::clamp(norm, 0.0f, 1.0f);
    return (1.0f - c * c) * 0.49f;
}

// Per-voice state holding one complete 16-oscillator PolypticOscillator<8>.
struct VoiceData
{
    Parameters params;
    PolypticOscillator<kEnOscBlock> osc;

    ADSR ampEnv;
    ADSR modEnv;
    SVF lpL, lpR;
    OnePoleHP hpL, hpR;
    Smoother glide;
    Smoother pressS;
    Smoother slideS;

    float bufL[kEnOscBlock]{};
    float bufR[kEnOscBlock]{};
    int bufPos = kEnOscBlock;

    int note = -1;
    float vel = 1.0f;
    bool droneActive = false;

    VoiceData() : osc(params)
    {
        params.balance = f(1.0f);
        params.root = f(36.0f);
        params.pitch = f(0.0f);
        params.spread = f(0.0f);
        params.detune = f(0.0f);
        params.modulation = {TWO, f(0.0f)};
        params.scale = {TWELVE, 2};
        params.twist = {FEEDBACK, f(0.0f)};
        params.warp = {FOLD, f(0.004f)};
        params.alt = {12, ALTERNATE, LOW_HIGH, f(0.28f), {}};
        params.new_note = f(60.0f);
        params.fine_tune = f(0.0f);
    }

    void resetFiltersAndEnvs()
    {
        ampEnv.reset();
        modEnv.reset();
        lpL.reset();
        lpR.reset();
        hpL.reset();
        hpR.reset();
        bufPos = kEnOscBlock;
        for (int i = 0; i < kEnOscBlock; ++i) bufL[i] = bufR[i] = 0.0f;
    }
};

static inline float gentleLimiter(float x)
{
    const float a = std::fabs(x);
    if (a <= 0.90f) return x;
    return (x > 0.0f ? 1.0f : -1.0f) * (0.90f + 0.10f * fastTanh((a - 0.90f) * 5.0f));
}

} // namespace

class Ensemble16 : public mpc::Plugin
{
public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Ensemble 16";
        i.vendor = "Tronje";
        i.uniqueId = MPC_FOURCC('T', '0', 'h', 'j');   // matches plugin.json "uid"
        i.version = 1000;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    Ensemble16() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        ensureEnOscTables();

        for (int v = 0; v < kMaxVoices; ++v)
            voices_[v].reset(new VoiceData());

        // --- Page 1: ENOSC ---
        addParam(floatParam("vol",        "Volume",      -40.0f,  6.0f, -6.0f, "dB", 1));   // Param 0 (harmless nudge)
        addParam(floatParam("pitch",      "Pitch",       -36.0f, 36.0f,  0.0f, "st", 1));
        addParam(floatParam("root",       "Root",        -36.0f, 36.0f,  0.0f, "st", 1));
        addParam(choiceParam("scale",     "Scale",       {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10"}, 2));
        addParam(choiceParam("bank",      "Bank",        {"12TET", "Oct.", "Free"}, 0));
        addParam(floatParam("spread",     "Spread",        0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam("balance",    "Balance",    -100.0f, 100.0f,  0.0f, "%", 0));
        addParam(floatParam("detune",     "Detune",        0.0f, 100.0f, 15.0f, "%", 0));
        addParam(boolParam ("freeze",     "Freeze",      false));
        addParam(floatParam("twist",      "Twist",         0.0f, 100.0f, 12.0f, "%", 0));
        addParam(floatParam("warp",       "Warp",          0.0f, 100.0f,  8.0f, "%", 0));
        addParam(choiceParam("twist_mode","Twist Mode",  {"Ramp", "Pulsar", "Crush"}, 0));
        addParam(choiceParam("warp_mode", "Warp Mode",   {"Fold", "Cheb", "Seg"}, 0));
        addParam(floatParam("cross_fm",   "Cross FM",      0.0f, 100.0f,  0.0f, "%", 0));
        addParam(choiceParam("fm_mode",   "FM Mode",     {"Up", "All", "Down"}, 1));
        addParam(boolParam ("drone",      "Drone",       false));

        // --- Page 2: SHIFT ---
        addParam(intParam   ("num_oscs",    "# Oscs",      1, 16, 12));
        addParam(choiceParam("stereo_mode", "Stereo Mode", {"Alt", "Lo/Hi", "Low/Rest"}, 0));
        addParam(floatParam ("crossfade",   "Crossfade",   0.0f, 100.0f, 25.0f, "%", 0));
        addParam(choiceParam("root_track",  "Root Track",  {"MIDI", "Fixed"}, 0));
        addParam(choiceParam("freeze_mode", "Freeze Mode", {"Alt", "Lo/Hi", "Low/Rest"}, 1));
        addParam(floatParam ("fine_tune",   "Fine Tune",  -100.0f, 100.0f, 0.0f, "ct", 0));
        addParam(intParam   ("octave",      "Octave",      -2, 2, 0));
        addParam(floatParam ("out_drive",   "Out Drive",   0.0f, 100.0f, 10.0f, "%", 0));
        addParam(choiceParam("voices",      "Voices",      {"Mono", "2", "4"}, 2));
        addParam(floatParam ("glide",       "Glide",       0.0f, 500.0f, 0.0f, "ms", 0, 0.5f));
        addParam(floatParam ("vel_amp",     "Vel>Amp",     0.0f, 100.0f, 65.0f, "%", 0));
        addParam(floatParam ("vel_warp",    "Vel>Warp",    0.0f, 100.0f, 20.0f, "%", 0));

        // --- Page 3: ENV ---
        addParam(logParam  ("amp_atk",    "Amp Attack",   1.0f, 5000.0f,  15.0f, "ms", 0));
        addParam(logParam  ("amp_dec",    "Amp Decay",    1.0f, 5000.0f, 400.0f, "ms", 0));
        addParam(floatParam("amp_sus",    "Amp Sustain",  0.0f,  100.0f,  85.0f, "%",  0));
        addParam(logParam  ("amp_rel",    "Amp Release",  1.0f, 5000.0f, 350.0f, "ms", 0));
        addParam(logParam  ("mod_atk",    "Mod Attack",   1.0f, 5000.0f,   5.0f, "ms", 0));
        addParam(logParam  ("mod_dec",    "Mod Decay",    1.0f, 5000.0f, 300.0f, "ms", 0));
        addParam(floatParam("mod_sus",    "Mod Sustain",  0.0f,  100.0f,   0.0f, "%",  0));
        addParam(logParam  ("mod_rel",    "Mod Release",  1.0f, 5000.0f, 250.0f, "ms", 0));
        addParam(floatParam("env_spread", "Env>Spread", -100.0f, 100.0f,   0.0f, "%",  0));
        addParam(floatParam("env_twist",  "Env>Twist",  -100.0f, 100.0f,   0.0f, "%",  0));
        addParam(floatParam("env_warp",   "Env>Warp",   -100.0f, 100.0f,   0.0f, "%",  0));
        addParam(floatParam("env_fm",     "Env>FM",     -100.0f, 100.0f,   0.0f, "%",  0));
        addParam(logParam  ("lp_cut",     "LP Cutoff",   80.0f, 18000.0f, 16000.0f, "Hz", 0));
        addParam(floatParam("lp_reso",    "LP Reso",      0.0f,   100.0f,     8.0f, "%",  0));
        addParam(floatParam("env_cut",    "Env>Cutoff", -100.0f,  100.0f,     0.0f, "%",  0));
        addParam(logParam  ("hp_cut",     "HP Cut",      20.0f,  1000.0f,    30.0f, "Hz", 0));

        // --- Page 4: MOD ---
        const std::vector<std::string> lfoShapes = {"Sine", "Tri", "S&H", "Rnd"};
        const std::vector<std::string> lfoDests = {"Off", "Spread", "Balance", "Twist", "Warp", "Cross FM", "Pitch", "Cutoff"};
        addParam(logParam   ("lfo1_rate",   "LFO1 Rate",   0.05f, 20.0f, 0.8f, "Hz", 2));
        addParam(choiceParam("lfo1_div",    "LFO1 Div",    divisionNames(), kDivisionQuarter));
        addParam(choiceParam("lfo1_shape",  "LFO1 Shape",  lfoShapes, 0));
        addParam(boolParam  ("lfo1_sync",   "LFO1 Sync",   false));
        addParam(choiceParam("lfo1_dest",   "LFO1 Dest",   lfoDests, 0));
        addParam(floatParam ("lfo1_depth",  "LFO1 Depth", -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(boolParam  ("lfo1_retrig", "LFO1 Retrig", false));
        addParam(floatParam ("lfo1_fade",   "LFO1 Fade",   0.0f, 3000.0f, 0.0f, "ms", 0, 0.5f));
        addParam(logParam   ("lfo2_rate",   "LFO2 Rate",   0.05f, 20.0f, 0.3f, "Hz", 2));
        addParam(choiceParam("lfo2_div",    "LFO2 Div",    divisionNames(), kDivisionHalf));
        addParam(choiceParam("lfo2_shape",  "LFO2 Shape",  lfoShapes, 1));
        addParam(boolParam  ("lfo2_sync",   "LFO2 Sync",   false));
        addParam(choiceParam("lfo2_dest",   "LFO2 Dest",   lfoDests, 0));
        addParam(floatParam ("lfo2_depth",  "LFO2 Depth", -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(boolParam  ("lfo2_retrig", "LFO2 Retrig", false));
        addParam(floatParam ("lfo2_fade",   "LFO2 Fade",   0.0f, 3000.0f, 0.0f, "ms", 0, 0.5f));

        if (numParams() != kNumParams)
            mpc::log("Ensemble16: parameter count mismatch (%d vs %d)", numParams(), (int)kNumParams);

        // Fixed MPE destinations — must be called LAST.
        enableMpe();

        // 8 built-in factory programs (no Presets/*.xpl shipped alongside).
        buildPrograms();
    }

    // Show the real scale name for the active Bank (12TET / Oct. / Free).
    bool formatValue(int index, float plainValue, std::string& out) override
    {
        if (index == kScale)
        {
            const int bank = mpc::clamp(getInt(kBank), 0, 2);
            const int sc = mpc::clamp((int)std::lround(plainValue), 0, 9);
            out = kScaleNames[bank][sc];
            return true;
        }
        return false;
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        if (sampleRate < 1000.0) sampleRate = 44100.0;
        sr_ = (float)sampleRate;
        g_enosc_sample_rate = sr_;

        for (auto& v : voices_)
        {
            v->ampEnv.setSampleRate(sampleRate);
            v->modEnv.setSampleRate(sampleRate);
            v->lpL.setSampleRate(sampleRate);
            v->lpR.setSampleRate(sampleRate);
            v->pressS.setTime(8.0f, sampleRate);
            v->slideS.setTime(8.0f, sampleRate);
            v->glide.setTime(get(kGlide), sampleRate);
            v->resetFiltersAndEnvs();
        }
        lfo1_.setSampleRate(sampleRate);
        lfo2_.setSampleRate(sampleRate);
        volume_.setTime(12.0f, sampleRate);
        volume_.snap(dbToGain(get(kVolume)));
    }

    void reset() override
    {
        alloc_.reset();
        mpeIn_.reset();
        for (auto& v : voices_)
        {
            v->note = -1;
            v->droneActive = false;
            v->resetFiltersAndEnvs();
            v->pressS.snap(0.0f);
            v->slideS.snap(0.0f);
        }
        lfo1_.reset(true, 0.0f);
        lfo2_.reset(true, 0.0f);
        volume_.snap(dbToGain(get(kVolume)));
    }

    void process(mpc::ProcessContext& ctx) override
    {
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        if (ctx.numFrames <= 0 || !outL) return;
        for (int i = 0; i < ctx.numFrames; ++i)
        {
            outL[i] = 0.0f;
            if (outR) outR[i] = 0.0f;
        }

        if (ctx.sampleRate > 1000.0)
        {
            g_enosc_sample_rate = (float)ctx.sampleRate;
            sr_ = (float)ctx.sampleRate;
        }

        // Read block parameters once.
        const mpc::MpeSettings mpeSet = mpe();
        const mpc::MpePerformance mpePerf = mpePerformance();
        mpeIn_.setSettings(mpeSet);

        const int vChoice = getInt(kVoices);
        const int maxVoices = (vChoice == 0) ? 1 : (vChoice == 1 ? 2 : kMaxVoices);
        const bool drone = getBool(kDrone);

        const float volGain = dbToGain(get(kVolume));
        volume_.setTarget(volGain);

        const float basePitch = get(kPitch) + get(kFineTune) * 0.01f;
        const float baseRoot = get(kRoot);
        const int octaveShift = getInt(kOctave) * 12;
        const int bank = mpc::clamp(getInt(kBank), 0, 2);
        const int scaleIdx = mpc::clamp(getInt(kScale), 0, 9);
        const float spread01 = get(kSpread) * 0.01f;
        const float balBi = get(kBalance) * 0.01f;
        const float detune01 = get(kDetune) * 0.01f;
        const bool freeze = getBool(kFreeze);
        const float twist01 = get(kTwist) * 0.01f;
        const float warp01 = get(kWarp) * 0.01f;
        const auto twistMode = static_cast<TwistMode>(mpc::clamp(getInt(kTwistMode), 0, 2));
        const auto warpMode = static_cast<WarpMode>(mpc::clamp(getInt(kWarpMode), 0, 2));
        const float fm01 = get(kCrossFm) * 0.01f;
        const auto fmMode = static_cast<ModulationMode>(mpc::clamp(getInt(kFmMode), 0, 2));

        const int numOsc = mpc::clamp(getInt(kNumOscs), 1, kMaxNumOsc);
        const auto stereoMode = static_cast<SplitMode>(mpc::clamp(getInt(kStereoMode), 0, 2));
        const auto freezeMode = static_cast<SplitMode>(mpc::clamp(getInt(kFreezeMode), 0, 2));
        const float xfade01 = get(kCrossfade) * 0.01f;
        const bool rootFixed = (getInt(kRootTrack) == 1);
        const float driveAmt = 1.0f + get(kOutDrive) * 0.03f;
        const float glideMs = get(kGlide);
        const float velAmpAmt = get(kVelAmp) * 0.01f;
        const float velWarpAmt = get(kVelWarp) * 0.01f;

        const float ampA = get(kAmpAtk), ampD = get(kAmpDec), ampS = get(kAmpSus) * 0.01f, ampR = get(kAmpRel);
        const float modA = get(kModAtk), modD = get(kModDec), modS = get(kModSus) * 0.01f, modR = get(kModRel);
        const float envSpread = get(kEnvSpread) * 0.01f;
        const float envTwist = get(kEnvTwist) * 0.01f;
        const float envWarp = get(kEnvWarp) * 0.01f;
        const float envFm = get(kEnvFm) * 0.01f;
        const float lpCutBase = get(kLpCutoff);
        const float lpReso = get(kLpReso) * 0.01f;
        const float envCutOct = get(kEnvCutoff) * 0.01f * 4.0f;
        const float hpCut = get(kHpCut);

        const int lfo1Shape = mpc::clamp(getInt(kLfo1Shape), 0, 3);
        const int lfo1Dest = getInt(kLfo1Dest);
        const float lfo1Depth = get(kLfo1Depth) * 0.01f;
        const bool lfo1Retrig = getBool(kLfo1Retrig);
        const float lfo1Fade = get(kLfo1Fade);
        lfo1_.configure(lfo1Shape, getBool(kLfo1Sync), get(kLfo1Rate), getInt(kLfo1Div), ctx.transport);

        const int lfo2Shape = mpc::clamp(getInt(kLfo2Shape), 0, 3);
        const int lfo2Dest = getInt(kLfo2Dest);
        const float lfo2Depth = get(kLfo2Depth) * 0.01f;
        const bool lfo2Retrig = getBool(kLfo2Retrig);
        const float lfo2Fade = get(kLfo2Fade);
        lfo2_.configure(lfo2Shape, getBool(kLfo2Sync), get(kLfo2Rate), getInt(kLfo2Div), ctx.transport);

        for (auto& v : voices_)
        {
            v->ampEnv.set(ampA, ampD, ampS, ampR);
            v->modEnv.set(modA, modD, modS, modR);
            v->glide.setTime(glideMs, sr_);
            v->hpL.setCutoff(hpCut, sr_);
            v->hpR.setCutoff(hpCut, sr_);
            v->params.scale.mode = static_cast<ScaleMode>(bank);
            v->params.scale.value = scaleIdx;
            v->params.twist.mode = twistMode;
            v->params.warp.mode = warpMode;
            v->params.modulation.mode = fmMode;
            v->params.alt.numOsc = numOsc;
            v->params.alt.stereo_mode = stereoMode;
            v->params.alt.freeze_mode = freezeMode;
            v->params.alt.crossfade_factor = f(enoscCrossfade(xfade01));
            v->params.detune = f(enoscDetune(detune01));
            v->osc.set_freeze(freeze);
        }

        // Keep Drone voice 0 alive even with no MIDI notes.
        if (drone)
        {
            VoiceData& v0 = *voices_[0];
            if (!v0.droneActive)
            {
                v0.droneActive = true;
                if (v0.note < 0) v0.note = 48;
                v0.glide.snap((float)v0.note);
                v0.vel = 1.0f;
            }
        }
        else if (voices_[0]->droneActive)
        {
            voices_[0]->droneActive = false;
            if (!alloc_.slot(0).held && !alloc_.slot(0).sustained)
            {
                voices_[0]->ampEnv.noteOff();
                voices_[0]->modEnv.noteOff();
            }
        }

        // Handle sample-accurate MIDI event splitting.
        int pos = 0;
        auto renderSpan = [&](int from, int to)
        {
            const int n = to - from;
            if (n <= 0) return;

            for (int i = from; i < to; ++i)
            {
                const float l1 = lfo1_.process(lfo1Shape) * lfo1Depth;
                const float l2 = lfo2_.process(lfo2Shape) * lfo2Depth;

                // Accumulate global LFO modulations.
                float modSpread = 0.0f, modBal = 0.0f, modTwist = 0.0f, modWarp = 0.0f;
                float modFm = 0.0f, modPitch = 0.0f, modCutOct = 0.0f;
                auto applyLfo = [&](int dest, float val)
                {
                    switch (dest)
                    {
                        case 1: modSpread += val; break;
                        case 2: modBal    += val; break;
                        case 3: modTwist  += val; break;
                        case 4: modWarp   += val; break;
                        case 5: modFm     += val; break;
                        case 6: modPitch  += val * 12.0f; break;
                        case 7: modCutOct += val * 3.0f; break;
                        default: break;
                    }
                };
                applyLfo(lfo1Dest, l1);
                applyLfo(lfo2Dest, l2);

                float sumL = 0.0f, sumR = 0.0f;
                const float voiceScale = (maxVoices == 1) ? 0.90f : (maxVoices == 2 ? 0.68f : 0.50f);

                for (int vi = 0; vi < maxVoices; ++vi)
                {
                    VoiceData& v = *voices_[vi];
                    const bool isDrone = (vi == 0 && drone);
                    if (!isDrone && !v.ampEnv.isActive())
                    {
                        if (alloc_.slot(vi).active) alloc_.voiceFinished(vi);
                        continue;
                    }

                    const int ch = alloc_.slot(vi).channel;
                    const float pressTarget = (mpeSet.enabled && mpePerf.pressOn) ? mpeIn_.pressure(ch) : 0.0f;
                    const float slideTarget = (mpeSet.enabled && mpePerf.slideOn) ? (mpeIn_.slide(ch) * 2.0f - 1.0f) : 0.0f;
                    v.pressS.setTarget(pressTarget);
                    v.slideS.setTarget(slideTarget);
                    const float press = v.pressS.process();
                    const float slide = v.slideS.process();
                    const float bend = mpeIn_.bendSemitones(ch) + mpeIn_.masterBend() * 2.0f;
                    const float notePos = v.glide.process() + bend;

                    const float aEnv = isDrone ? 1.0f : v.ampEnv.process();
                    const float mEnv = isDrone ? 0.0f : v.modEnv.process();

                    // Refill the 8-sample 4ms/enosc block whenever exhausted.
                    if (v.bufPos >= kEnOscBlock)
                    {
                        const float sp = mpc::clamp(spread01 + envSpread * mEnv + modSpread + slide * 0.25f, 0.0f, 1.0f);
                        const float bl = mpc::clamp(balBi + modBal, -1.0f, 1.0f);
                        const float tw = mpc::clamp(twist01 + envTwist * mEnv + modTwist + slide * 0.35f, 0.0f, 1.0f);
                        const float wp = mpc::clamp(warp01 + envWarp * mEnv + modWarp + velWarpAmt * v.vel * 0.5f + press * 0.38f, 0.0f, 1.0f);
                        const float fm = mpc::clamp(fm01 + envFm * mEnv + modFm + press * 0.22f, 0.0f, 1.0f);

                        if (rootFixed)
                        {
                            v.params.root = f(mpc::clamp(36.0f + baseRoot + (float)octaveShift, 0.0f, 120.0f));
                            v.params.pitch = f(mpc::clamp(notePos - 48.0f + basePitch + modPitch, -48.0f, 48.0f));
                        }
                        else
                        {
                            v.params.root = f(mpc::clamp(notePos + baseRoot + (float)octaveShift, 0.0f, 120.0f));
                            v.params.pitch = f(mpc::clamp(basePitch + modPitch, -48.0f, 48.0f));
                        }
                        v.params.spread = f(enoscSpread(sp));
                        v.params.balance = f(enoscBalance(bl));
                        v.params.twist.value = f(enoscTwist(twistMode, tw));
                        v.params.warp.value = f(enoscWarp(warpMode, wp));
                        v.params.modulation.value = f(enoscModulation(fmMode, fm, numOsc));

                        Buffer<Frame, kEnOscBlock> block{};
                        v.osc.Process(block);
                        for (int k = 0; k < kEnOscBlock; ++k)
                        {
                            v.bufL[k] = (float)block[k].l.repr() * (1.0f / 8388608.0f);
                            v.bufR[k] = (float)block[k].r.repr() * (1.0f / 8388608.0f);
                        }
                        v.bufPos = 0;

                        // Update SVF coefficients at control rate (every 8 samples).
                        const float cutOct = envCutOct * mEnv + modCutOct + press * 1.5f;
                        const float cutHz = mpc::clamp(lpCutBase * std::exp2(cutOct), 40.0f, sr_ * 0.45f);
                        v.lpL.set(cutHz, lpReso);
                        v.lpR.set(cutHz, lpReso);
                    }

                    float sL = v.bufL[v.bufPos];
                    float sR = v.bufR[v.bufPos];
                    ++v.bufPos;

                    if (driveAmt > 1.01f)
                    {
                        sL = fastTanh(sL * driveAmt);
                        sR = fastTanh(sR * driveAmt);
                    }
                    sL = v.lpL.process(v.hpL.process(sL), SVF::Mode::Lowpass);
                    sR = v.lpR.process(v.hpR.process(sR), SVF::Mode::Lowpass);

                    const float velGain = isDrone ? 1.0f : (1.0f - velAmpAmt + velAmpAmt * v.vel);
                    const float g = aEnv * velGain * voiceScale;
                    sumL += sL * g;
                    sumR += sR * g;
                }

                // Silence inactive voices past maxVoices.
                if (!std::isfinite(sumL)) sumL = 0.0f;
                if (!std::isfinite(sumR)) sumR = 0.0f;
                const float mg = volume_.process();
                outL[i] = gentleLimiter(sumL * mg);
                if (outR) outR[i] = gentleLimiter(sumR * mg);
            }
        };

        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            const int evPos = mpc::clamp(ev.sampleOffset, pos, ctx.numFrames);
            if (evPos > pos)
            {
                renderSpan(pos, evPos);
                pos = evPos;
            }
            if (mpeIn_.handle(ev)) continue;

            if (ev.isNoteOn())
            {
                const int note = mpc::clamp(ev.note(), 0, 127);
                const int vel = mpc::clamp(ev.velocity(), 0, 127);
                int vIdx = alloc_.noteOn(note, vel, nullptr, ev.channel());
                if (vIdx < 0 || vIdx >= maxVoices) vIdx = 0;
                VoiceData& v = *voices_[vIdx];
                const bool legato = (maxVoices == 1 && v.ampEnv.isActive());
                v.note = note;
                v.vel = (float)vel / 127.0f;
                if (glideMs <= 1.0f || !legato)
                    v.glide.snap((float)note);
                else
                    v.glide.setTarget((float)note);
                v.glide.setTarget((float)note);
                v.pressS.snap(mpeSet.enabled ? mpeIn_.pressure(ev.channel()) : 0.0f);
                v.slideS.snap(mpeSet.enabled ? (mpeIn_.slide(ev.channel()) * 2.0f - 1.0f) : 0.0f);
                v.ampEnv.noteOn();
                v.modEnv.noteOn();
                if (lfo1Retrig) lfo1_.reset(true, lfo1Fade);
                if (lfo2Retrig) lfo2_.reset(true, lfo2Fade);
            }
            else if (ev.isNoteOff())
            {
                const int vIdx = alloc_.noteOff(ev.note(), mpeSet.enabled ? ev.channel() : -1);
                if (vIdx >= 0 && vIdx < kMaxVoices)
                {
                    voices_[vIdx]->ampEnv.noteOff();
                    voices_[vIdx]->modEnv.noteOff();
                }
            }
            else if (ev.isController() && ev.controller() == 64)
            {
                alloc_.setSustain(ev.controllerValue() >= 64, [&](int vIdx) {
                    if (vIdx >= 0 && vIdx < kMaxVoices)
                    {
                        voices_[vIdx]->ampEnv.noteOff();
                        voices_[vIdx]->modEnv.noteOff();
                    }
                });
            }
            else if (ev.isAllNotesOff())
            {
                alloc_.allNotesOff([&](int vIdx) {
                    if (vIdx >= 0 && vIdx < kMaxVoices)
                    {
                        voices_[vIdx]->ampEnv.noteOff();
                        voices_[vIdx]->modEnv.noteOff();
                    }
                });
            }
        }
        renderSpan(pos, ctx.numFrames);
    }

private:
    void buildPrograms()
    {
        auto base = [this]() {
            std::vector<float> p(kNumParams, 0.0f);
            for (int i = 0; i < kNumParams; ++i) p[(size_t)i] = params_default(i);
            return p;
        };

        // 0: Init Ensemble (warm 12-osc major triad pad)
        addProgram("Init Ensemble", base());

        // 1: Glass Choir (just intonation + pulsar shimmer + slow attack)
        {
            auto p = base();
            p[kBank] = 1; p[kScale] = 7; p[kSpread] = 52; p[kBalance] = 18;
            p[kDetune] = 22; p[kTwistMode] = 1; p[kTwist] = 26; p[kWarp] = 4;
            p[kNumOscs] = 16; p[kAmpAtk] = 420; p[kAmpRel] = 950; p[kLpCutoff] = 9500;
            p[kLfo1Dest] = 2; p[kLfo1Depth] = 35; p[kLfo1Rate] = 0.25f;
            addProgram("Glass Choir", p);
        }
        // 2: Just Organ (odd harmonics, tight envelope, warm fold)
        {
            auto p = base();
            p[kBank] = 1; p[kScale] = 3; p[kSpread] = 44; p[kBalance] = -15;
            p[kDetune] = 8; p[kTwist] = 0; p[kWarp] = 18; p[kAmpAtk] = 6;
            p[kAmpDec] = 120; p[kAmpSus] = 95; p[kAmpRel] = 140; p[kLpCutoff] = 7200;
            addProgram("Just Organ", p);
        }
        // 3: West Coast Fold (cheby + wavefold + punchy mod envelope)
        {
            auto p = base();
            p[kBank] = 0; p[kScale] = 3; p[kSpread] = 38; p[kDetune] = 14;
            p[kTwistMode] = 0; p[kTwist] = 28; p[kWarpMode] = 0; p[kWarp] = 38;
            p[kCrossFm] = 18; p[kEnvWarp] = 55; p[kEnvTwist] = 35; p[kModDec] = 220;
            p[kLpCutoff] = 12000; p[kOutDrive] = 25;
            addProgram("West Coast Fold", p);
        }
        // 4: Metallic Bells (Cross FM + Crush + short glassy decay)
        {
            auto p = base();
            p[kBank] = 0; p[kScale] = 1; p[kSpread] = 60; p[kBalance] = 25;
            p[kTwistMode] = 2; p[kTwist] = 20; p[kWarpMode] = 1; p[kWarp] = 30;
            p[kCrossFm] = 42; p[kFmMode] = 0; p[kAmpAtk] = 2; p[kAmpDec] = 900;
            p[kAmpSus] = 0; p[kAmpRel] = 1200; p[kEnvFm] = 40;
            addProgram("Metallic Bells", p);
        }
        // 5: Bohlen Drone (microtonal Bohlen-Pierce scale, lush slow evolution)
        {
            auto p = base();
            p[kBank] = 2; p[kScale] = 5; p[kSpread] = 68; p[kBalance] = -10;
            p[kDetune] = 26; p[kTwist] = 22; p[kWarpMode] = 2; p[kWarp] = 28;
            p[kNumOscs] = 16; p[kStereoMode] = 1; p[kAmpAtk] = 800; p[kAmpRel] = 1600;
            p[kLfo1Dest] = 1; p[kLfo1Depth] = 28; p[kLfo1Rate] = 0.14f;
            p[kLfo2Dest] = 3; p[kLfo2Depth] = 32; p[kLfo2Rate] = 0.09f;
            addProgram("Bohlen Drone", p);
        }
        // 6: Scale Keys (Fixed root — keyboard plays through the scale!)
        {
            auto p = base();
            p[kBank] = 0; p[kScale] = 4; p[kRootTrack] = 1; p[kSpread] = 48;
            p[kTwist] = 18; p[kWarp] = 22; p[kAmpAtk] = 8; p[kAmpDec] = 320;
            p[kAmpSus] = 55; p[kAmpRel] = 300; p[kVoices] = 1; p[kGlide] = 45;
            addProgram("Scale Keys", p);
        }
        // 7: Sub Swarm (tight detuned unison bass/lead)
        {
            auto p = base();
            p[kBank] = 0; p[kScale] = 0; p[kSpread] = 6; p[kBalance] = -40;
            p[kDetune] = 48; p[kOctave] = -1; p[kTwistMode] = 0; p[kTwist] = 45;
            p[kWarp] = 26; p[kOutDrive] = 35; p[kLpCutoff] = 1400; p[kLpReso] = 22;
            p[kEnvCutoff] = 65; p[kVoices] = 0; p[kGlide] = 30;
            addProgram("Sub Swarm", p);
        }
    }

    float params_default(int index) const
    {
        return param(index).def;
    }

    float sr_ = 48000.0f;
    std::unique_ptr<VoiceData> voices_[kMaxVoices];
    VoiceAllocator<kMaxVoices> alloc_;
    MpeInput mpeIn_;
    ModLFO lfo1_, lfo2_;
    Smoother volume_;
};

MPC_PLUGIN_ENTRY(Ensemble16)
