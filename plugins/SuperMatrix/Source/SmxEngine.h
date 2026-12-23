#pragma once

// ============================================================================
//  Super Matrix - voice engine
//
//  One voice architecture that covers both Oberheim generations:
//    Matrix-6 / 6R / 1000 : 2 DCOs (saw<>tri morph + pulse, noise on DCO2),
//                           CEM3396 4-pole low-pass, 3 envelopes, 2 LFOs,
//                           2 ramps, 1 tracking generator, 10 matrix slots
//                           plus 18 dedicated modulation paths.
//    Matrix-12 / Xpander  : 15-mode pole-mixing VCF, 5 envelopes, 5 LFOs,
//                           4 ramps, 3 tracking generators, 20 matrix slots,
//                           VCO2>VCO1 FM, lag modes.
//
//  Modulation runs at control rate (every kCtl samples, ~0.35 ms at 44.1 kHz,
//  close to the hardware's own update rate); oscillators, sync, FM and the
//  filter run per sample with linear interpolation of the control values.
// ============================================================================

#include "SmxParams.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>

namespace smx
{
constexpr int kMaxVoices = 32;
constexpr int kCtl = 16;
constexpr int kScopeSize = 1024;

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------
inline float fastTanh (float x)
{
    x = juce::jlimit (-3.0f, 3.0f, x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float fastTan (float x)
{
    const float x2 = x * x;
    return x * (1.0f + x2 * (0.3333333f + x2 * (0.1333333f + x2 * 0.0539683f)));
}

inline float polyBlep (float t, float dt)
{
    if (dt <= 0.0f) return 0.0f;
    if (t < dt)            { const float x = t / dt;          return x + x - x * x - 1.0f; }
    if (t > 1.0f - dt)     { const float x = (t - 1.0f) / dt; return x * x + x + x + 1.0f; }
    return 0.0f;
}

inline float noteToHz (float note) { return 440.0f * std::exp2 ((note - 69.0f) * (1.0f / 12.0f)); }

struct Rng
{
    juce::uint32 s = 0x12345678u;
    void seed (juce::uint32 v) { s = v ? v : 0x9E3779B9u; }
    inline float bipolar() { s = s * 1664525u + 1013904223u; return (float) (s >> 8) * (2.0f / 16777216.0f) - 1.0f; }
    inline float unipolar() { return 0.5f * (bipolar() + 1.0f); }
};

// Oberheim Xpander pole-mixing table: out = a*u + b*y1 + c*y2 + d*y3 + e*y4
inline const float* poleMix (int mode)
{
    static const float t[15][5] = {
        { 0, 1, 0, 0, 0 },  { 0, 0, 1, 0, 0 },   { 0, 0, 0, 1, 0 },   { 0, 0, 0, 0, 1 },     // LP1..LP4
        { 1, -1, 0, 0, 0 }, { 1, -2, 1, 0, 0 },  { 1, -3, 3, -1, 0 },                          // HP1..HP3
        { 0, 2, -2, 0, 0 }, { 0, 0, 4, -8, 4 },                                                // BP2, BP4
        { 1, -2, 2, 0, 0 }, { 1, -3, 6, -4, 0 },                                               // notch, phase
        { 0, 1, -2, 1, 0 }, { 0, 1, -3, 3, -1 }, { 0, 1, -2, 2, 0 }, { 0, 1, -3, 6, -4 }       // + LP1 variants
    };
    return t[juce::jlimit (0, 14, mode)];
}

// What one note carries beyond key and velocity. All zero (as with plain MIDI) changes nothing.
struct PerNote
{
    int id = -1;             // the host's note id (VST3 note expression)
    int channel = 0;         // MPE member channel, 0 = not tied to one
    float tuning = 0.0f;     // semitones, from the note on
    float expression = 0.0f; // semitones, from VST3 note expression
    float bend = 0.0f;       // semitones, from the MPE channel's pitch bend
    float pressure = 0.0f;   // 0..1
    float timbre = -1.0f;    // 0..1, < 0 = none: LEVER 3 is the global one
    float semitones() const noexcept { return tuning + expression + bend; }
    bool onChannel (int c) const noexcept { return c == 0 || channel == 0 || channel == c; }
};

// Performance controls shared by all voices.
struct Globals
{
    float bend = 0.0f, wheel = 0.0f, pressure = 0.0f, ped1 = 0.0f, ped2 = 0.0f, lever3 = 0.0f;
    float vib = 0.0f;          // global vibrato value, already scaled by its amount
    bool  vibWrapped = false;
};

// ---------------------------------------------------------------------------
//  DADSR envelope (control rate)
// ---------------------------------------------------------------------------
struct Envelope
{
    enum Stage { Idle, Delay, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float level = 0.0f, timer = 0.0f;
    bool pendingRelease = false;

    void reset() { stage = Idle; level = 0.0f; timer = 0.0f; pendingRelease = false; }

    void trigger (bool resetLevel)
    {
        if (resetLevel || stage == Idle)
            level = 0.0f;
        stage = Delay;
        timer = 0.0f;
        pendingRelease = false;
    }

    void gateOff (int mode)
    {
        const bool freeRun = (mode & 2) != 0;
        if (stage == Idle || stage == Release)
            return;
        if (freeRun && (stage == Delay || stage == Attack || stage == Decay))
            pendingRelease = true;
        else
            stage = Release;
    }

    // dly/atk/dcy/rel in units (0..63), sus 0..1
    void tick (float dt, float dly, float atk, float dcy, float sus, float rel, int mode)
    {
        const bool dadr = (mode & 1) != 0;
        switch (stage)
        {
            case Idle: level = 0.0f; break;
            case Delay:
                timer += dt;
                if (timer >= delaySeconds (dly)) { stage = Attack; }
                break;
            case Attack:
            {
                // Analog-style charge toward an overshoot target: punchy start, soft top.
                const float t = envSeconds (atk);
                level += (1.3f - level) * (1.0f - std::exp (-dt / (t * 0.68f)));
                if (level >= 1.0f) { level = 1.0f; stage = Decay; }
                break;
            }
            case Decay:
            {
                const float t = envSeconds (dcy);
                level = sus + (level - sus) * std::exp (-dt * 4.6f / t);
                if (std::abs (level - sus) < 0.002f)
                {
                    level = sus;
                    stage = (dadr || pendingRelease) ? Release : Sustain;
                }
                break;
            }
            case Sustain:
                level += (sus - level) * 0.2f;
                if (pendingRelease) stage = Release;
                break;
            case Release:
            {
                const float t = envSeconds (rel);
                level *= std::exp (-dt * 4.6f / t);
                if (level < 1.0e-4f) { level = 0.0f; stage = Idle; }
                break;
            }
        }
    }
};

// ---------------------------------------------------------------------------
//  Voice
// ---------------------------------------------------------------------------
class Voice
{
public:
    int  index = 0;
    bool active = false, gate = false;
    int  note = -1;
    juce::uint32 age = 0;
    float uniOffset = 0.0f;  // -1..+1 position inside a unison stack
    PerNote pn;              // this note's own pitch, pressure and timbre (0.4.0)
    float pan = 0.0f;        // -1..+1 base pan from the voice index

    void prepare (double sr, int idx)
    {
        sampleRate = (float) sr;
        index = idx;
        rng.seed ((juce::uint32) (0xA5A5u + idx * 7919u));
        pan = (idx % 2 == 0 ? -1.0f : 1.0f) * (0.35f + 0.65f * (float) ((idx / 2) % 3) / 2.0f);
        driftPitch = rng.bipolar();
        driftCut = rng.bipolar();
        reset();
    }

    void reset()
    {
        active = gate = false;
        note = -1;
        pn = {};
        for (auto& e : envs) e.reset();
        for (auto& s : ys) s = 0.0f;
        for (auto& r : rampVal) r = 0.0f;
        for (auto& l : lfoOut) l = 0.0f;
        cur.fill (0.0f); inc.fill (0.0f);
        silentSamples = 0;
        releasedSamples = 0;
    }

    float level() const { return active ? juce::jmax (envs[1].level, peak) : 0.0f; }

    void noteOn (int n, float vel, bool newGate, juce::uint32 newAge, const float* P, const PerNote& perNote = {})
    {
        pn = perNote;
        const bool wasActive = active;
        note = n;
        velocity = vel;
        age = newAge;

        if (! wasActive)
        {
            lagNote = (float) n;
            // A hardware voice's VCF keeps ringing between notes when its
            // resonance is up: start with some of that energy, so a short
            // envelope sweep "pings" it (THIP). Below self-oscillation it
            // dies away within the VCA's attack.
            for (auto& y : ys) y = 0.25f * rng.bipolar();
            fbState = ys[3];
            cur.fill (0.0f); inc.fill (0.0f);
            first = true;
            for (int k = 0; k < pi::numLfos; ++k)
                lfoPhase[k] = rng.unipolar();
            ph1 = rng.unipolar(); ph2 = rng.unipolar();
            ctlCount = 0;
        }
        lagStart = lagNote;

        // Lag: glide unless "legato" demands an already-held key.
        const bool legatoOnly = P[pi::misc (pi::legato)] > 0.5f;
        if (legatoOnly && newGate)
            lagNote = (float) n;

        if (newGate && P[pi::vco (0, pi::vClick)] > 0.5f) ph1 = 0.0f;
        if (newGate && P[pi::vco (1, pi::vClick)] > 0.5f) ph2 = 0.0f;

        randomVal = rng.bipolar();
        trigger (newGate, P);
        gate = true;
        active = true;
        silentSamples = 0;
        releasedSamples = 0;
    }

    void noteOff (float relVel, const float* P)
    {
        if (! gate) return;
        gate = false;
        releaseVel = relVel;
        for (int k = 0; k < pi::numEnvs; ++k)
            envs[k].gateOff ((int) P[pi::env (k, pi::eMode)]);
        for (int k = 0; k < pi::numRamps; ++k)
            if ((int) P[pi::ramp (k, pi::rTrig)] == 3) rampVal[k] = 0.0f;   // external gated
    }

    void legatoTo (int n, const float* P, const PerNote& perNote = {})
    {
        pn = perNote;
        lagStart = lagNote;
        note = n;
        trigger (false, P);
    }

    // Renders numSamples, adding into L/R.
    void render (float* L, float* R, int numSamples, const float* P, const Globals& G)
    {
        if (! active) return;

        int pos = 0;
        while (pos < numSamples)
        {
            if (ctlCount <= 0)
            {
                controlTick (P, G);
                ctlCount = kCtl;
            }
            const int n = juce::jmin (ctlCount, numSamples - pos);
            renderAudio (L + pos, R + pos, n);
            pos += n;
            ctlCount -= n;
        }

        // Voice end detection: gate off and (near) silent for 60 ms, or 40 s after release.
        if (! gate)
        {
            releasedSamples += numSamples;
            if (peak < 3.0e-5f) silentSamples += numSamples; else silentSamples = 0;
            if (silentSamples > (int) (0.06f * sampleRate) || releasedSamples > (int) (40.0f * sampleRate))
            {
                active = false;
                note = -1;
            }
        }
        peak *= 0.9f;
    }

private:
    // ------------------------------------------------------------------
    void trigger (bool single, const float* P)
    {
        for (int k = 0; k < pi::numEnvs; ++k)
        {
            const bool multi = (int) P[pi::env (k, pi::eTrig)] == 1;
            if (single || multi)
                envs[k].trigger (P[pi::env (k, pi::eReset)] > 0.5f);
        }
        for (int k = 0; k < pi::numLfos; ++k)
        {
            const int t = (int) P[pi::lfo (k, pi::lTrig)];
            if ((t == 1 && single) || t == 2)
                lfoPhase[k] = P[pi::lfo (k, pi::lRetrig)] / 32.0f;
        }
        for (int k = 0; k < pi::numRamps; ++k)
        {
            const int t = (int) P[pi::ramp (k, pi::rTrig)];
            if (single || t == 1)
                rampVal[k] = 0.0f;
        }
    }

    // ------------------------------------------------------------------
    void controlTick (const float* P, const Globals& G)
    {
        const float dt = (float) kCtl / sampleRate;
        float src[NumSrc] {};
        float mod[NumDst] {};

        // --- the previous tick's values feed this tick's matrix (hardware-like 1-tick latency)
        src[sGate] = gate ? 1.0f : 0.0f;
        src[sVel] = velocity;
        src[sRelVel] = releaseVel;
        const float pressure = juce::jmax (G.pressure, pn.pressure);
        const float pnSt = pn.semitones();
        src[sPressure] = pressure;
        src[sPed1] = G.ped1;
        src[sPed2] = G.ped2;
        src[sBend] = G.bend;
        src[sWheel] = G.wheel;
        src[sLever3] = pn.timbre >= 0.0f ? pn.timbre : G.lever3;
        src[sRandom] = randomVal;
        src[sVib] = G.vib;
        src[sKbd] = ((float) note - 36.0f) / 63.0f;
        src[sLag] = (lagNote - 36.0f) / 63.0f;
        for (int k = 0; k < pi::numEnvs; ++k)   src[sEnv1 + k] = envOut[k];
        for (int k = 0; k < pi::numLfos; ++k)   src[sLfo1 + k] = lfoOut[k];
        for (int k = 0; k < pi::numRamps; ++k)  src[sRamp1 + k] = rampVal[k];
        for (int k = 0; k < pi::numTracks; ++k) src[sTrk1 + k] = trackOut[k];

        // --- modulation matrix
        for (int m = 0; m < pi::numMods; ++m)
        {
            const int s = (int) P[pi::mod (m, pi::mSrc)];
            const int d = (int) P[pi::mod (m, pi::mDst)];
            const float a = P[pi::mod (m, pi::mAmt)];
            if (s > 0 && s < NumSrc && d > 0 && d < NumDst && a != 0.0f)
                mod[d] += src[s] * a;
        }

        auto fx = [P] (int f) { return P[pi::fixed (f)]; };

        // --- lag (portamento)
        {
            const float rateU = P[pi::misc (pi::lagRate)] + mod[dLagRate] + fx (pi::fxVelLag) * velocity;
            const float t = lagSeconds (juce::jlimit (0.0f, 63.0f, rateU));
            const float target = (float) note;
            if (t <= 0.0f) lagNote = target;
            else
            {
                switch ((int) P[pi::misc (pi::lagMode)])
                {
                    case 0: { const float step = 12.0f * dt / t; lagNote += juce::jlimit (-step, step, target - lagNote); break; }
                    case 1: { const float span = std::abs (target - lagStart);
                              const float step = juce::jmax (0.01f, span) * dt / t;
                              lagNote += juce::jlimit (-step, step, target - lagNote); break; }
                    default: lagNote += (target - lagNote) * (1.0f - std::exp (-dt * 3.0f / t)); break;
                }
            }
            if (std::abs (target - lagNote) < 0.001f) { lagNote = target; lagStart = target; }
        }

        // --- LFOs
        for (int k = 0; k < pi::numLfos; ++k)
        {
            float spd = P[pi::lfo (k, pi::lSpd)] + mod[dLfo1Spd + 2 * k];
            if (k == 0) spd += fx (pi::fxPresLfo1) * pressure;
            if (k == 1) spd += fx (pi::fxKbdLfo2) * src[sKbd];
            const float hz = lfoHz (juce::jlimit (0.0f, 63.0f, spd));
            lfoPhase[k] += hz * dt;
            lfoWrapped[k] = false;
            if (lfoPhase[k] >= 1.0f)
            {
                lfoPhase[k] -= std::floor (lfoPhase[k]);
                lfoWrapped[k] = true;
                lfoHeld[k] = rng.bipolar();
                const int s = (int) P[pi::lfo (k, pi::lSrc)];
                lfoSampled[k] = (s > 0 && s < NumSrc) ? src[s] : 0.0f;
            }

            const float p = lfoPhase[k];
            float w = 0.0f;
            switch ((int) P[pi::lfo (k, pi::lWave)])
            {
                case 0: w = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;   // tri
                case 1: w = 2.0f * p - 1.0f; break;                                // up saw
                case 2: w = 1.0f - 2.0f * p; break;                                // down saw
                case 3: w = p < 0.5f ? 1.0f : -1.0f; break;                        // square
                case 4: w = lfoHeld[k]; break;                                     // random (per cycle)
                case 5: w = rng.bipolar(); break;                                  // noise
                default: w = lfoSampled[k]; break;                                 // S&H
            }

            if (P[pi::lfo (k, pi::lLag)] > 0.5f)
                lfoLagState[k] += (w - lfoLagState[k]) * (1.0f - std::exp (-dt / 0.035f));
            else
                lfoLagState[k] = w;

            float amp = P[pi::lfo (k, pi::lAmp)] + mod[dLfo1Spd + 2 * k + 1];
            if (k == 0) amp += fx (pi::fxRamp1Lfo1) * rampVal[0];
            if (k == 1) amp += fx (pi::fxRamp2Lfo2) * rampVal[1];
            lfoOut[k] = lfoLagState[k] * juce::jlimit (0.0f, 63.0f, amp) / 63.0f;
        }

        // --- envelopes
        for (int k = 0; k < pi::numEnvs; ++k)
        {
            const int lt = (int) P[pi::env (k, pi::eLfoTrig)];
            if (lt > 0)
            {
                const bool wrapped = lt <= 5 ? lfoWrapped[lt - 1] : G.vibWrapped;
                const bool gated = P[pi::env (k, pi::eGated)] > 0.5f;
                if (wrapped && (! gated || gate))
                    envs[k].trigger (P[pi::env (k, pi::eReset)] > 0.5f);
            }

            const int b = dEnv1Dly + 5 * k;
            const float sus = juce::jlimit (0.0f, 1.0f, P[pi::env (k, pi::eSus)] / 63.0f);
            envs[k].tick (dt,
                          juce::jlimit (0.0f, 63.0f, P[pi::env (k, pi::eDly)] + mod[b]),
                          juce::jlimit (0.0f, 63.0f, P[pi::env (k, pi::eAtk)] + mod[b + 1]),
                          juce::jlimit (0.0f, 63.0f, P[pi::env (k, pi::eDcy)] + mod[b + 2]),
                          sus,
                          juce::jlimit (0.0f, 63.0f, P[pi::env (k, pi::eRel)] + mod[b + 3]),
                          (int) P[pi::env (k, pi::eMode)]);

            float amp = P[pi::env (k, pi::eAmp)] + mod[b + 4];
            if (k < 3) amp += fx (pi::fxVelEnv1 + k) * velocity;
            envOut[k] = envs[k].level * juce::jlimit (0.0f, 63.0f, amp) / 63.0f;
        }

        // --- ramps
        for (int k = 0; k < pi::numRamps; ++k)
        {
            const float t = rampSeconds (P[pi::ramp (k, pi::rRate)]);
            rampVal[k] = t <= 0.0f ? 1.0f : juce::jmin (1.0f, rampVal[k] + dt / t);
        }

        // --- tracking generators
        for (int k = 0; k < pi::numTracks; ++k)
        {
            const int s = (int) P[pi::track (k, pi::tSrc)];
            float x = (s > 0 && s < NumSrc) ? src[s] : 0.0f;
            if (s == sBend || s == sRandom || (s >= sLfo1 && s <= sLfo5) || s == sVib)
                x = 0.5f * (x + 1.0f);
            x = juce::jlimit (0.0f, 1.0f, x) * 4.0f;
            const int seg = juce::jmin (3, (int) x);
            const float fr = x - (float) seg;
            const float a = P[pi::track (k, pi::tP1 + seg)], bb = P[pi::track (k, pi::tP1 + seg + 1)];
            trackOut[k] = (a + (bb - a) * fr) / 63.0f;
        }

        // --- slow analog drift
        const float analog = P[pi::analog] / 63.0f;
        driftPitch += (rng.bipolar() - driftPitch) * 0.0015f;
        const float drift = driftPitch * analog * 0.09f;   // up to ~ +/- 9 cents

        // --- pitch
        const float bendSt = G.bend * P[pi::bendRange];
        const float vibSt = G.vib * 1.5f;
        const float octave = std::round (P[pi::octave]) * 12.0f;
        const float uniSt = uniOffset * P[pi::uniDetune] / 63.0f * 0.35f;

        float semis[2];
        for (int o = 0; o < 2; ++o)
        {
            const bool kbd = P[pi::vco (o, pi::vKbd)] > 0.5f;
            const bool lag = P[pi::vco (o, pi::vLag)] > 0.5f;
            float s = kbd ? (lag ? lagNote : (float) note) + pnSt : 60.0f;
            s += P[pi::vco (o, pi::vFreq)] + P[pi::vco (o, pi::vDetune)] * 0.016f;
            if (P[pi::vco (o, pi::vBend)] > 0.5f) s += bendSt;
            if (P[pi::vco (o, pi::vVib)] > 0.5f)  s += vibSt;
            s += (o == 0 ? fx (pi::fxLfo1Dco1) : fx (pi::fxLfo1Dco2)) * lfoOut[0];
            s += mod[o == 0 ? dV1Freq : dV2Freq];
            s += octave + drift * (o == 0 ? 1.0f : -0.7f) + uniSt;
            semis[o] = juce::jlimit (-24.0f, 150.0f, s);
        }

        const float nyq = 0.45f;
        float tgt[NumI];
        tgt[iDt1] = juce::jmin (nyq, noteToHz (semis[0]) / sampleRate);
        tgt[iDt2] = juce::jmin (nyq, noteToHz (semis[1]) / sampleRate);

        auto pwOf = [] (float u) { return juce::jlimit (0.03f, 0.97f, 0.5f + (u - 31.5f) / 63.0f * 0.96f); };
        tgt[iPw1] = pwOf (P[pi::vco (0, pi::vPw)] + mod[dV1Pw] + fx (pi::fxLfo2Pw1) * lfoOut[1]);
        tgt[iPw2] = pwOf (P[pi::vco (1, pi::vPw)] + mod[dV2Pw] + fx (pi::fxLfo2Pw2) * lfoOut[1]);
        tgt[iSh1] = juce::jlimit (0.0f, 1.0f, (P[pi::vco (0, pi::vShape)] + mod[dV1Shape]) / 63.0f);
        tgt[iSh2] = juce::jlimit (0.0f, 1.0f, (P[pi::vco (1, pi::vShape)] + mod[dV2Shape]) / 63.0f);
        tgt[iG1] = juce::jlimit (0.0f, 1.0f, (P[pi::vco (0, pi::vVol)] + mod[dV1Vol] + mod[dMix]) / 63.0f);
        tgt[iG2] = juce::jlimit (0.0f, 1.0f, (P[pi::vco (1, pi::vVol)] + mod[dV2Vol] - mod[dMix]) / 63.0f);
        tgt[iNoise] = juce::jlimit (0.0f, 1.0f, mod[dNoise] / 63.0f);

        // --- filter
        {
            const bool kbd = P[pi::misc (pi::fKbd)] > 0.5f;
            const bool lag = P[pi::misc (pi::fLag)] > 0.5f;
            float u = P[pi::misc (pi::cutoff)];
            // Keyboard tracking, 1 semitone per key, from C1 (note 24). Matrix
            // patches with tracking store their cutoff ~35 units lower than
            // patches without it (median 20 vs 55 over the factory banks):
            // tracking from C1 restores that offset around middle C.
            if (kbd) u += (lag ? lagNote : (float) note) + pnSt - 24.0f;
            if (P[pi::misc (pi::fBend)] > 0.5f) u += bendSt;
            if (P[pi::misc (pi::fVib)] > 0.5f)  u += vibSt;
            u += fx (pi::fxEnv1Vcf) * envOut[0] + fx (pi::fxPresVcf) * pressure;
            u += mod[dVcfFreq];
            u += driftCut * analog * 1.5f;
            tgt[iCut] = juce::jlimit (-10.0f, 150.0f, u);
            tgt[iRes] = juce::jlimit (0.0f, 1.0f, (P[pi::misc (pi::res)] + mod[dVcfRes]) / 63.0f);
            float fm = P[pi::misc (pi::fmAmt)] + mod[dVcfFm] + fx (pi::fxEnv3Fm) * envOut[2] + fx (pi::fxPresFm) * pressure;
            tgt[iFm] = juce::jlimit (0.0f, 63.0f, fm) / 63.0f;
            tgt[iDrive] = juce::jlimit (0.0f, 63.0f, P[pi::drive] + mod[dDrive]) / 63.0f;
        }

        // --- VCAs
        {
            const float v1 = P[pi::misc (pi::vca1)] + fx (pi::fxVelVca1) * velocity + mod[dVca1];
            const float v2 = P[pi::misc (pi::vca2)] + fx (pi::fxEnv2Vca2) * envOut[1] + mod[dVca2];
            tgt[iAmp] = juce::jlimit (0.0f, 1.0f, v1 / 63.0f) * juce::jlimit (0.0f, 1.0f, v2 / 63.0f);
        }

        // --- pan
        {
            const float p = juce::jlimit (-1.0f, 1.0f, pan * P[pi::spread] / 63.0f + mod[dPan] / 63.0f);
            tgt[iPanL] = std::sqrt (0.5f * (1.0f - p)) * 1.41421356f;
            tgt[iPanR] = std::sqrt (0.5f * (1.0f + p)) * 1.41421356f;
        }

        // Static per-tick settings for the audio loop
        fMode = (int) P[pi::misc (pi::fMode)];
        syncMode = (int) P[pi::misc (pi::sync)];
        syncDir = (int) P[pi::misc (pi::syncDir)];
        fmRoute = (int) P[pi::misc (pi::fmRoute)];
        wave1 = P[pi::vco (0, pi::vWave)] > 0.5f; pulse1 = P[pi::vco (0, pi::vPulse)] > 0.5f; noise1 = P[pi::vco (0, pi::vNoise)] > 0.5f;
        wave2 = P[pi::vco (1, pi::vWave)] > 0.5f; pulse2 = P[pi::vco (1, pi::vPulse)] > 0.5f; noise2 = P[pi::vco (1, pi::vNoise)] > 0.5f;

        const float invN = 1.0f / (float) kCtl;
        for (int i = 0; i < NumI; ++i)
        {
            if (first) cur[(size_t) i] = tgt[i];
            inc[(size_t) i] = (tgt[i] - cur[(size_t) i]) * invN;
        }
        first = false;
    }

    // ------------------------------------------------------------------
    inline float dco (float& ph, float dt, float dir, float shape, float pw, bool wave, bool pulse)
    {
        float out = 0.0f;
        if (wave)
        {
            float saw = 2.0f * ph - 1.0f;
            saw -= dir * polyBlep (ph, dt);
            const float tri = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
            out += saw + (tri - saw) * shape;
        }
        if (pulse)
        {
            float pl = ph < pw ? 1.0f : -1.0f;
            pl += dir * polyBlep (ph, dt);
            float t2 = ph - pw; if (t2 < 0.0f) t2 += 1.0f;
            pl -= dir * polyBlep (t2, dt);
            out += pl * 0.85f;
        }
        return out;
    }

    void renderAudio (float* L, float* R, int n)
    {
        const float* mix = poleMix (fMode);
        const float kPi = juce::MathConstants<float>::pi;

        for (int i = 0; i < n; ++i)
        {
            for (int k = 0; k < NumI; ++k) cur[(size_t) k] += inc[(size_t) k];

            float dt1 = cur[iDt1], dt2 = cur[iDt2];
            const float fm = cur[iFm];

            // DCO2 -> DCO1 exponential FM uses the previous DCO2 sample
            if (fmRoute == 2 && fm > 0.0f)
                dt1 = juce::jmin (0.45f, dt1 * std::exp2 (lastO2 * fm * 2.5f));

            // --- phase advance with sync
            const float d1 = dir1 * dt1, d2 = dir2 * dt2;
            ph1 += d1; ph2 += d2;
            bool wrap1 = false, wrap2 = false;
            if (ph1 >= 1.0f) { ph1 -= 1.0f; wrap1 = true; } else if (ph1 < 0.0f) { ph1 += 1.0f; }
            if (ph2 >= 1.0f) { ph2 -= 1.0f; wrap2 = true; } else if (ph2 < 0.0f) { ph2 += 1.0f; }

            if (syncMode > 0)
            {
                // syncDir 0: DCO1 follows DCO2 (Matrix), 1: DCO2 follows DCO1 (Xpander)
                const bool masterWrapped = syncDir == 0 ? wrap2 : wrap1;
                if (masterWrapped)
                {
                    float& sp = syncDir == 0 ? ph1 : ph2;
                    float& sd = syncDir == 0 ? dir1 : dir2;
                    const float mph = syncDir == 0 ? ph2 : ph1;
                    const float mdt = syncDir == 0 ? dt2 : dt1;
                    const float sdt = syncDir == 0 ? dt1 : dt2;
                    if (syncMode == 3)                         sp = mph / juce::jmax (1.0e-6f, mdt) * sdt;
                    else if (syncMode == 2) { if (sp > 0.5f)   sp = mph / juce::jmax (1.0e-6f, mdt) * sdt; }
                    else                                       sd = -sd;    // soft: reverse direction
                }
            }
            else { dir1 = 1.0f; dir2 = 1.0f; }

            float o1 = dco (ph1, dt1, dir1, cur[iSh1], cur[iPw1], wave1, pulse1);
            float o2 = dco (ph2, dt2, dir2, cur[iSh2], cur[iPw2], wave2, pulse2);
            const float nz = noise1 || noise2 || cur[iNoise] > 0.0f ? rng.bipolar() : 0.0f;
            if (noise1) o1 += nz;
            if (noise2) o2 += nz;
            lastO2 = o2;

            // + circuit noise (about -70 dB): with the DCOs off and resonance up, as in
            // Matrix "ping" patches (THIP, ZAP, CHIME), it starts the VCF oscillating.
            float x = o1 * cur[iG1] + o2 * cur[iG2] + nz * cur[iNoise] + rng.bipolar() * 3.0e-4f;

            // --- VCF: ZDF one-pole cascade with saturated feedback, Xpander pole mixing
            float cutU = cur[iCut];
            if (fm > 0.0f && fmRoute < 2)
                cutU += fm * 40.0f * (fmRoute == 0 ? o1 : o2);
            const float fc = juce::jlimit (12.0f, sampleRate * 0.42f, cutoffHz (cutU));
            const float g = fastTan (kPi * fc / sampleRate);
            const float G = g / (1.0f + g);
            const float k = cur[iRes] * 4.15f;
            const float drv = 1.0f + cur[iDrive] * 3.2f;

            const float in = fastTanh (x * 0.55f * drv);
            const float u = in - fastTanh (fbState) * k;
            float y = u;
            float stage[4];
            for (int s = 0; s < 4; ++s)
            {
                const float v = (y - ys[s]) * G;
                const float out = v + ys[s];
                ys[s] = out + v;
                y = out;
                stage[s] = out;
            }
            fbState = stage[3];

            float f = mix[0] * u + mix[1] * stage[0] + mix[2] * stage[1] + mix[3] * stage[2] + mix[4] * stage[3];
            f *= (1.0f + 0.45f * k) / (0.75f + 0.25f * drv);

            if (! std::isfinite (f)) { ys[0] = ys[1] = ys[2] = ys[3] = fbState = 0.0f; f = 0.0f; }

            const float outv = f * cur[iAmp] * 0.32f;
            peak = juce::jmax (peak, std::abs (outv));
            L[i] += outv * cur[iPanL];
            R[i] += outv * cur[iPanR];
        }
    }

    enum Interp { iDt1 = 0, iDt2, iPw1, iPw2, iSh1, iSh2, iG1, iG2, iNoise, iCut, iRes, iFm, iDrive, iAmp, iPanL, iPanR, NumI };

    float sampleRate = 44100.0f;
    float velocity = 0.0f, releaseVel = 0.0f, randomVal = 0.0f;
    float lagNote = 60.0f, lagStart = 60.0f;
    float ph1 = 0.0f, ph2 = 0.0f, dir1 = 1.0f, dir2 = 1.0f, lastO2 = 0.0f;
    float ys[4] {}, fbState = 0.0f;
    float driftPitch = 0.0f, driftCut = 0.0f;
    float peak = 0.0f;
    int ctlCount = 0;
    int silentSamples = 0, releasedSamples = 0;
    bool first = true;

    std::array<Envelope, pi::numEnvs> envs;
    float envOut[pi::numEnvs] {};
    float lfoPhase[pi::numLfos] {}, lfoOut[pi::numLfos] {}, lfoHeld[pi::numLfos] {}, lfoSampled[pi::numLfos] {}, lfoLagState[pi::numLfos] {};
    bool lfoWrapped[pi::numLfos] {};
    float rampVal[pi::numRamps] {};
    float trackOut[pi::numTracks] {};

    std::array<float, NumI> cur {}, inc {};
    int fMode = 3, syncMode = 0, syncDir = 0, fmRoute = 0;
    bool wave1 = true, pulse1 = false, noise1 = false, wave2 = true, pulse2 = false, noise2 = false;

    Rng rng;
};

// ---------------------------------------------------------------------------
//  Engine: voice allocation (Reassign / Rotate / Unison / Rob), global vibrato
// ---------------------------------------------------------------------------
class Engine
{
public:
    Globals globals;
    std::atomic<juce::uint32> activeMask { 0 };
    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopePos { 0 };

    void prepare (double sr)
    {
        sampleRate = (float) sr;
        for (int i = 0; i < kMaxVoices; ++i)
            voices[(size_t) i].prepare (sr, i);
        heldCount = 0;
        dcL = dcR = 0.0f;
    }

    void allNotesOff (const float* P)
    {
        for (auto& v : voices) v.noteOff (0.0f, P);
        heldCount = 0;
    }

    void allSoundOff()
    {
        for (auto& v : voices) v.reset();
        heldCount = 0;
    }

    // Applies f (PerNote&) to every sounding voice whose note matches.
    template <typename Match, typename Fn>
    void forNotes (Match&& match, Fn&& f)
    {
        for (int i = 0; i < heldCount; ++i) if (match (held[i], heldPn[i])) f (heldPn[i]);
        for (auto& v : voices) if (v.active && match (v.note, v.pn)) f (v.pn);
    }

    void noteOn (int note, float vel, const float* P, const PerNote& pn = {})
    {
        const int mode = (int) P[pi::kbMode];
        const int poly = lists::polyCount ((int) P[pi::poly]);

        if (mode == 2) // unison
        {
            const bool wasHeld = heldCount > 0;
            pushHeld (note, pn);
            const int uni = juce::jlimit (1, poly, juce::roundToInt (P[pi::uniVoices]));
            if (uni != lastUni) { for (auto& v : voices) if (v.active) v.noteOff (0.0f, P); lastUni = uni; }

            for (int i = 0; i < uni; ++i)
            {
                auto& v = voices[(size_t) i];
                v.uniOffset = uni > 1 ? (2.0f * (float) i / (float) (uni - 1) - 1.0f) : 0.0f;
                if (wasHeld && v.gate) v.legatoTo (note, P, pn);
                else                   v.noteOn (note, vel, true, ++counter, P, pn);
            }
            return;
        }

        lastUni = 0;
        for (auto& v : voices) v.uniOffset = 0.0f;

        // Re-strike of a held note reuses its voice.
        for (int i = 0; i < poly; ++i)
        {
            auto& v = voices[(size_t) i];
            if (v.active && v.note == note && v.pn.onChannel (pn.channel))
            {
                v.noteOn (note, vel, ! v.gate, ++counter, P, pn);
                return;
            }
        }

        int pick = -1;
        if (mode == 1)  // rotate
        {
            for (int t = 0; t < poly && pick < 0; ++t)
            {
                const int i = (rotor + t) % poly;
                if (! voices[(size_t) i].gate) pick = i;
            }
            if (pick < 0) pick = rotor % poly;
            rotor = (pick + 1) % poly;
        }
        else            // reassign (prefer the voice that last played this note, then the oldest free)
        {
            juce::uint32 oldest = 0xffffffffu;
            for (int i = 0; i < poly; ++i)
            {
                const auto& v = voices[(size_t) i];
                if (! v.active) { if (pick < 0 || v.age < oldest) { pick = i; oldest = v.age; } }
            }
            if (pick < 0)
            {
                // steal: quietest released voice first, then the oldest held one
                float best = 1.0e9f;
                for (int i = 0; i < poly; ++i)
                {
                    const auto& v = voices[(size_t) i];
                    if (! v.gate && v.level() < best) { best = v.level(); pick = i; }
                }
                if (pick < 0)
                {
                    oldest = 0xffffffffu;
                    for (int i = 0; i < poly; ++i)
                        if (voices[(size_t) i].age < oldest) { oldest = voices[(size_t) i].age; pick = i; }
                }
            }
        }

        if (pick >= 0)
            voices[(size_t) pick].noteOn (note, vel, true, ++counter, P, pn);
    }

    void noteOff (int note, float relVel, const float* P, int channel = 0)   // channel 0: any
    {
        if ((int) P[pi::kbMode] == 2)
        {
            const bool wasTop = heldCount > 0 && held[heldCount - 1] == note;
            removeHeld (note);
            if (heldCount > 0 && wasTop)
            {
                for (auto& v : voices) if (v.gate) v.legatoTo (held[heldCount - 1], P, heldPn[heldCount - 1]);
            }
            else if (heldCount == 0)
            {
                for (auto& v : voices) v.noteOff (relVel, P);
            }
            return;
        }

        for (auto& v : voices)
            if (v.gate && v.note == note && v.pn.onChannel (channel))
                v.noteOff (relVel, P);
    }

    void render (float* L, float* R, int numSamples, const float* P)
    {
        // Global vibrato advances once per block segment (control-rate accuracy is enough).
        tickVibrato (numSamples, P);

        juce::uint32 mask = 0;
        for (int i = 0; i < kMaxVoices; ++i)
        {
            auto& v = voices[(size_t) i];
            if (v.active)
            {
                v.render (L, R, numSamples, P, globals);
                if (v.active) mask |= (1u << i);
            }
        }
        activeMask.store (mask, std::memory_order_relaxed);

        const float gain = juce::Decibels::decibelsToGain (P[pi::master], -60.0f);
        int sp = scopePos.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            // DC blocker + gentle output limiter
            float l = L[i] * gain, r = R[i] * gain;
            const float hl = l - dcXl + 0.9995f * dcL; dcXl = l; dcL = hl;
            const float hr = r - dcXr + 0.9995f * dcR; dcXr = r; dcR = hr;
            L[i] = softClip (hl);
            R[i] = softClip (hr);
            scope[(size_t) sp] = 0.5f * (L[i] + R[i]);
            sp = (sp + 1) % kScopeSize;
        }
        scopePos.store (sp, std::memory_order_relaxed);
    }

    int activeCount() const
    {
        int n = 0;
        for (const auto& v : voices) if (v.active) ++n;
        return n;
    }

private:
    static float softClip (float x)
    {
        constexpr float knee = 0.8f;
        const float a = std::abs (x);
        if (a <= knee) return x;
        const float s = knee + (1.0f - knee) * std::tanh ((a - knee) / (1.0f - knee));
        return x < 0.0f ? -s : s;
    }

    void tickVibrato (int numSamples, const float* P)
    {
        const float hz = lfoHz (P[pi::vib (pi::vibSpd)]);
        vibPhase += hz * (float) numSamples / sampleRate;
        globals.vibWrapped = false;
        if (vibPhase >= 1.0f) { vibPhase -= std::floor (vibPhase); globals.vibWrapped = true; vibHeld = vibRng.bipolar(); }
        const float p = vibPhase;
        float w = 0.0f;
        switch ((int) P[pi::vib (pi::vibWave)])
        {
            case 0: w = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;
            case 1: w = 2.0f * p - 1.0f; break;
            case 2: w = 1.0f - 2.0f * p; break;
            case 3: w = p < 0.5f ? 1.0f : -1.0f; break;
            case 4: w = vibHeld; break;
            default: w = vibRng.bipolar(); break;
        }
        const float amt = juce::jlimit (0.0f, 63.0f, P[pi::vib (pi::vibAmp)] + P[pi::vib (pi::vibWheel)] * globals.wheel);
        globals.vib = w * amt / 63.0f;
    }

    void pushHeld (int note, const PerNote& pn)
    {
        removeHeld (note);
        if (heldCount < 128) { heldPn[heldCount] = pn; held[heldCount++] = note; }
    }

    void removeHeld (int note)
    {
        int w = 0;
        for (int i = 0; i < heldCount; ++i)
            if (held[i] != note) { heldPn[w] = heldPn[i]; held[w++] = held[i]; }
        heldCount = w;
    }

    std::array<Voice, kMaxVoices> voices;
    float sampleRate = 44100.0f;
    juce::uint32 counter = 0;
    int rotor = 0, lastUni = 0;
    int held[128] {};
    PerNote heldPn[128] {};
    int heldCount = 0;
    float vibPhase = 0.0f, vibHeld = 0.0f;
    Rng vibRng;
    float dcL = 0.0f, dcR = 0.0f, dcXl = 0.0f, dcXr = 0.0f;
};
} // namespace smx
