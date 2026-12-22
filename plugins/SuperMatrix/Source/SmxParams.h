#pragma once

// ============================================================================
//  Super Matrix - parameter model
//
//  One table is the single source of truth for the processor (APVTS layout),
//  the engine (index constants), the SysEx importers and the UI.
//
//  Most values use the hardware's own units: 0..63 for levels, times and rates,
//  0..127 for the VCF frequency, -63..+63 for modulation amounts. A patch
//  imported from a Matrix-6/1000 or Matrix-12/Xpander dump lands on exactly the
//  numbers the original front panel showed.
// ============================================================================

#include <juce_core/juce_core.h>
#include <cmath>
#include <vector>
#include <map>

namespace smx
{
// ---------------------------------------------------------------------------
//  Unit conversions (shared by the engine and the value read-outs)
// ---------------------------------------------------------------------------
inline float envSeconds (float u)       { return u < 0.25f ? 0.0005f : 0.0015f * std::exp (u * 0.148f); }   // 1.5 ms .. 16 s
inline float delaySeconds (float u)     { return u < 0.5f ? 0.0f : 0.0015f * std::exp (u * 0.148f); }
inline float lfoHz (float u)            { return 0.06f * std::exp (u * 0.0985f); }                           // 0.06 .. 30 Hz
inline float cutoffHz (float u)         { return 16.35f * std::exp2 (u / 12.0f); }                          // 1 unit = 1 semitone
inline float lagSeconds (float u)       { return u < 0.5f ? 0.0f : 0.002f * std::exp (u * 0.125f); }         // 0 .. 5 s
inline float rampSeconds (float u)      { return u < 0.5f ? 0.0f : 0.0015f * std::exp (u * 0.148f); }

inline juce::String secondsText (float s)
{
    if (s <= 0.0f)   return "0 ms";
    if (s < 0.01f)   return juce::String (s * 1000.0f, 1) + " ms";
    if (s < 1.0f)    return juce::String (juce::roundToInt (s * 1000.0f)) + " ms";
    return juce::String (s, 2) + " s";
}

inline juce::String hzText (float hz)
{
    if (hz >= 1000.0f) return juce::String (hz / 1000.0f, 2) + " kHz";
    if (hz >= 100.0f)  return juce::String (juce::roundToInt (hz)) + " Hz";
    if (hz >= 10.0f)   return juce::String (hz, 1) + " Hz";
    return juce::String (hz, 2) + " Hz";
}

// ---------------------------------------------------------------------------
//  Choice lists
// ---------------------------------------------------------------------------
namespace lists
{
inline juce::StringArray sources()
{
    return { "OFF",
             "ENV 1", "ENV 2", "ENV 3", "ENV 4", "ENV 5",
             "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5",
             "VIB",
             "RAMP 1", "RAMP 2", "RAMP 3", "RAMP 4",
             "KEYBD", "LAG",
             "TRACK 1", "TRACK 2", "TRACK 3",
             "GATE", "VELOC", "REL VEL", "PRESSURE",
             "PEDAL 1", "PEDAL 2", "BEND", "MOD WHL", "LEVER 3", "RANDOM" };
}

inline juce::StringArray dests()
{
    return { "OFF",
             "DCO1 FREQ", "DCO1 PW", "DCO1 SHAPE", "DCO1 VOL",
             "DCO2 FREQ", "DCO2 PW", "DCO2 SHAPE", "DCO2 VOL",
             "MIX",
             "VCF FREQ", "VCF RES", "VCF FM",
             "VCA 1", "VCA 2",
             "ENV1 DLY", "ENV1 ATK", "ENV1 DCY", "ENV1 REL", "ENV1 AMP",
             "ENV2 DLY", "ENV2 ATK", "ENV2 DCY", "ENV2 REL", "ENV2 AMP",
             "ENV3 DLY", "ENV3 ATK", "ENV3 DCY", "ENV3 REL", "ENV3 AMP",
             "ENV4 DLY", "ENV4 ATK", "ENV4 DCY", "ENV4 REL", "ENV4 AMP",
             "ENV5 DLY", "ENV5 ATK", "ENV5 DCY", "ENV5 REL", "ENV5 AMP",
             "LFO1 SPD", "LFO1 AMP", "LFO2 SPD", "LFO2 AMP", "LFO3 SPD", "LFO3 AMP",
             "LFO4 SPD", "LFO4 AMP", "LFO5 SPD", "LFO5 AMP",
             "LAG RATE", "PAN", "DRIVE", "NOISE" };
}

inline juce::StringArray filterModes()
{
    return { "LP 1", "LP 2", "LP 3", "LP 4", "HP 1", "HP 2", "HP 3", "BP 2", "BP 4",
             "NOTCH", "PHASE", "HP2+LP", "HP3+LP", "NTCH+LP", "PHS+LP" };
}

inline juce::StringArray lfoWaves()   { return { "TRI", "UP SAW", "DN SAW", "SQUARE", "RANDOM", "NOISE", "S & H" }; }
inline juce::StringArray vibWaves()   { return { "TRI", "UP SAW", "DN SAW", "SQUARE", "RANDOM", "NOISE" }; }
inline juce::StringArray lfoTrigs()   { return { "FREE", "SINGLE", "MULTI", "EXTERN" }; }
inline juce::StringArray envTrigs()   { return { "SINGLE", "MULTI" }; }
inline juce::StringArray envModes()   { return { "NORMAL", "DADR", "FREE RUN", "DADR+FR" }; }
inline juce::StringArray envLfoTrig() { return { "KEYS", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5", "VIB" }; }
inline juce::StringArray rampTrigs()  { return { "SINGLE", "MULTI", "EXTERN", "EXT GATE" }; }
inline juce::StringArray syncModes()  { return { "OFF", "SOFT", "MEDIUM", "HARD" }; }
inline juce::StringArray syncDirs()   { return { "1 TO 2", "2 TO 1" }; }   // "1 to 2": DCO1 follows DCO2 (Matrix); "2 to 1": DCO2 follows DCO1 (Xpander)
inline juce::StringArray fmRoutes()   { return { "DCO1>VCF", "DCO2>VCF", "DCO2>DCO1" }; }
inline juce::StringArray lagModes()   { return { "LIN SPEED", "LIN TIME", "EXPO" }; }
inline juce::StringArray kbModes()    { return { "REASSIGN", "ROTATE", "UNISON", "REAS+ROB" }; }
inline juce::StringArray polyModes()  { return { "6", "8", "12", "16", "32" }; }
inline int polyCount (int index)      { static const int n[] = { 6, 8, 12, 16, 32 }; return n[juce::jlimit (0, 4, index)]; }
} // namespace lists

// Source indices (match lists::sources())
enum Src
{
    sOff = 0, sEnv1, sEnv2, sEnv3, sEnv4, sEnv5, sLfo1, sLfo2, sLfo3, sLfo4, sLfo5, sVib,
    sRamp1, sRamp2, sRamp3, sRamp4, sKbd, sLag, sTrk1, sTrk2, sTrk3, sGate, sVel, sRelVel,
    sPressure, sPed1, sPed2, sBend, sWheel, sLever3, sRandom, NumSrc
};

// Destination indices (match lists::dests())
enum Dst
{
    dOff = 0, dV1Freq, dV1Pw, dV1Shape, dV1Vol, dV2Freq, dV2Pw, dV2Shape, dV2Vol, dMix,
    dVcfFreq, dVcfRes, dVcfFm, dVca1, dVca2,
    dEnv1Dly, // + 5 * (env) + field   (DLY ATK DCY REL AMP)
    dLfo1Spd = dEnv1Dly + 25,          // + 2 * (lfo) + (0 speed, 1 amp)
    dLagRate = dLfo1Spd + 10,
    dPan, dDrive, dNoise, NumDst
};

// ---------------------------------------------------------------------------
//  Parameter index layout
// ---------------------------------------------------------------------------
namespace pi
{
enum Global { master = 0, poly, kbMode, uniVoices, uniDetune, octave, bendRange, analog, drive, spread, NumGlobal };

enum VcoF { vFreq = 0, vDetune, vPw, vShape, vVol, vWave, vPulse, vNoise, vKbd, vLag, vBend, vVib, vClick, NumVcoF };
constexpr int vcoBase = NumGlobal;
constexpr int vco (int n, int f) { return vcoBase + n * NumVcoF + f; }   // n = 0..1

enum MiscF { sync = 0, syncDir, cutoff, res, fMode, fKbd, fLag, fBend, fVib, fmAmt, fmRoute,
             vca1, vca2, lagRate, lagMode, legato, NumMisc };
constexpr int miscBase = vcoBase + 2 * NumVcoF;
constexpr int misc (int f) { return miscBase + f; }

// Matrix-6/1000 dedicated ("fixed") modulation paths
enum FixedF { fxLfo1Dco1 = 0, fxLfo2Pw1, fxLfo1Dco2, fxLfo2Pw2, fxEnv1Vcf, fxPresVcf, fxVelVca1, fxEnv2Vca2,
              fxVelEnv1, fxVelEnv2, fxVelEnv3, fxRamp1Lfo1, fxRamp2Lfo2, fxVelLag, fxEnv3Fm, fxPresFm,
              fxPresLfo1, fxKbdLfo2, NumFixed };
constexpr int fixedBase = miscBase + NumMisc;
constexpr int fixed (int f) { return fixedBase + f; }

enum EnvF { eDly = 0, eAtk, eDcy, eSus, eRel, eAmp, eTrig, eReset, eMode, eLfoTrig, eGated, NumEnvF };
constexpr int numEnvs = 5;
constexpr int envBase = fixedBase + NumFixed;
constexpr int env (int n, int f) { return envBase + n * NumEnvF + f; }

enum LfoF { lSpd = 0, lWave, lTrig, lRetrig, lLag, lSrc, lAmp, NumLfoF };
constexpr int numLfos = 5;
constexpr int lfoBase = envBase + numEnvs * NumEnvF;
constexpr int lfo (int n, int f) { return lfoBase + n * NumLfoF + f; }

enum VibF { vibSpd = 0, vibWave, vibAmp, vibWheel, NumVibF };
constexpr int vibBase = lfoBase + numLfos * NumLfoF;
constexpr int vib (int f) { return vibBase + f; }

enum RampF { rRate = 0, rTrig, NumRampF };
constexpr int numRamps = 4;
constexpr int rampBase = vibBase + NumVibF;
constexpr int ramp (int n, int f) { return rampBase + n * NumRampF + f; }

enum TrackF { tSrc = 0, tP1, tP2, tP3, tP4, tP5, NumTrackF };
constexpr int numTracks = 3;
constexpr int trackBase = rampBase + numRamps * NumRampF;
constexpr int track (int n, int f) { return trackBase + n * NumTrackF + f; }

enum ModF { mSrc = 0, mAmt, mDst, NumModF };
constexpr int numMods = 20;
constexpr int modBase = trackBase + numTracks * NumTrackF;
constexpr int mod (int n, int f) { return modBase + n * NumModF + f; }

constexpr int NumParams = modBase + numMods * NumModF;
} // namespace pi

// ---------------------------------------------------------------------------
//  Parameter definitions
// ---------------------------------------------------------------------------
enum class Kind { Float, Choice, Bool };
enum class Fmt  { Plain, Signed, EnvTime, Delay, LfoRate, Cutoff, LagTime, RampTime, Db, Semis, Detune, Octave, Percent, Pw };

struct ParamDef
{
    juce::String id, name, group;
    Kind kind = Kind::Float;
    float lo = 0.0f, hi = 63.0f, def = 0.0f;
    Fmt fmt = Fmt::Plain;
    juce::StringArray choices;
};

inline juce::String formatValue (Fmt f, float v)
{
    const int iv = juce::roundToInt (v);
    switch (f)
    {
        case Fmt::Signed:   return (iv > 0 ? "+" : "") + juce::String (iv);
        case Fmt::EnvTime:  return juce::String (iv) + "  " + secondsText (envSeconds (v));
        case Fmt::Delay:    return juce::String (iv) + "  " + secondsText (delaySeconds (v));
        case Fmt::LfoRate:  return juce::String (iv) + "  " + hzText (lfoHz (v));
        case Fmt::Cutoff:   return juce::String (iv) + "  " + hzText (cutoffHz (v));
        case Fmt::LagTime:  return juce::String (iv) + "  " + secondsText (lagSeconds (v));
        case Fmt::RampTime: return juce::String (iv) + "  " + secondsText (rampSeconds (v));
        case Fmt::Db:       return juce::String (v, 1) + " dB";
        case Fmt::Semis:    return juce::String (iv) + " st";
        case Fmt::Detune:   return (iv > 0 ? "+" : "") + juce::String (iv);
        case Fmt::Octave:   return (iv > 0 ? "+" : "") + juce::String (iv) + " oct";
        case Fmt::Percent:  return juce::String (juce::roundToInt (v / 63.0f * 100.0f)) + " %";
        case Fmt::Pw:       return juce::String (iv) + (iv == 31 ? "  SQUARE" : "");
        case Fmt::Plain:
        default:            return juce::String (iv);
    }
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        std::vector<ParamDef> d;
        d.reserve ((size_t) pi::NumParams);

        auto fl = [&d] (juce::String id, juce::String name, juce::String group,
                        float lo, float hi, float def, Fmt fmt = Fmt::Plain)
        {
            ParamDef p; p.id = id; p.name = name; p.group = group; p.kind = Kind::Float;
            p.lo = lo; p.hi = hi; p.def = def; p.fmt = fmt;
            d.push_back (p);
        };
        auto ch = [&d] (juce::String id, juce::String name, juce::String group,
                        juce::StringArray choices, int def)
        {
            ParamDef p; p.id = id; p.name = name; p.group = group; p.kind = Kind::Choice;
            p.lo = 0.0f; p.hi = (float) (choices.size() - 1); p.def = (float) def; p.choices = choices;
            d.push_back (p);
        };
        auto bo = [&d] (juce::String id, juce::String name, juce::String group, bool def)
        {
            ParamDef p; p.id = id; p.name = name; p.group = group; p.kind = Kind::Bool;
            p.lo = 0.0f; p.hi = 1.0f; p.def = def ? 1.0f : 0.0f;
            d.push_back (p);
        };

        // ---- global -------------------------------------------------------
        fl ("master", "Master Volume", "MASTER", -60.0f, 6.0f, -8.0f, Fmt::Db);
        ch ("poly", "Voices", "MASTER", lists::polyModes(), 3);
        ch ("kbmode", "Keyboard Mode", "MASTER", lists::kbModes(), 0);
        fl ("univoices", "Unison Voices", "MASTER", 1.0f, 8.0f, 4.0f);
        fl ("unidetune", "Unison Detune", "MASTER", 0.0f, 63.0f, 14.0f);
        fl ("octave", "Octave", "MASTER", -2.0f, 2.0f, 0.0f, Fmt::Octave);
        fl ("bendrange", "Bend Range", "MASTER", 0.0f, 12.0f, 2.0f, Fmt::Semis);
        fl ("analog", "Analog Drift", "MASTER", 0.0f, 63.0f, 10.0f);
        fl ("drive", "CEM Drive", "MASTER", 0.0f, 63.0f, 12.0f);
        fl ("spread", "Stereo Spread", "MASTER", 0.0f, 63.0f, 22.0f, Fmt::Percent);

        // ---- DCO 1 / DCO 2 ------------------------------------------------
        for (int n = 0; n < 2; ++n)
        {
            const juce::String p = "v" + juce::String (n + 1);
            const juce::String g = "DCO " + juce::String (n + 1);
            fl (p + "freq", g + " Frequency", g, 0.0f, 63.0f, n == 0 ? 0.0f : 0.0f, Fmt::Semis);
            fl (p + "detune", g + " Detune", g, -31.0f, 31.0f, n == 0 ? 0.0f : 4.0f, Fmt::Detune);
            fl (p + "pw", g + " Pulse Width", g, 0.0f, 63.0f, 31.0f, Fmt::Pw);
            fl (p + "shape", g + " Wave Shape", g, 0.0f, 63.0f, 0.0f);
            fl (p + "vol", g + " Volume", g, 0.0f, 63.0f, n == 0 ? 50.0f : 44.0f);
            bo (p + "wave", g + " Wave On", g, true);
            bo (p + "pulse", g + " Pulse On", g, false);
            bo (p + "noise", g + " Noise On", g, false);
            bo (p + "kbd", g + " Keyboard Track", g, true);
            bo (p + "lag", g + " Lag (Portamento)", g, false);
            bo (p + "bend", g + " Lever 1 (Bend)", g, true);
            bo (p + "vib", g + " Vibrato", g, true);
            bo (p + "click", g + " Click (Phase Reset)", g, false);
        }

        // ---- sync / VCF / FM / VCA / lag ----------------------------------
        ch ("sync", "Sync Mode", "SYNC", lists::syncModes(), 0);
        ch ("syncdir", "Sync Direction", "SYNC", lists::syncDirs(), 0);
        fl ("cutoff", "VCF Frequency", "VCF", 0.0f, 127.0f, 62.0f, Fmt::Cutoff);
        fl ("res", "VCF Resonance", "VCF", 0.0f, 63.0f, 8.0f);
        ch ("fmode", "VCF Mode", "VCF", lists::filterModes(), 3);
        bo ("fkbd", "VCF Keyboard Track", "VCF", true);
        bo ("flag", "VCF Lag", "VCF", false);
        bo ("fbend", "VCF Lever 1", "VCF", false);
        bo ("fvib", "VCF Vibrato", "VCF", false);
        fl ("fmamt", "FM Amount", "FM", 0.0f, 63.0f, 0.0f);
        ch ("fmroute", "FM Route", "FM", lists::fmRoutes(), 0);
        fl ("vca1", "VCA 1 Level", "VCA", 0.0f, 63.0f, 63.0f);
        fl ("vca2", "VCA 2 Level", "VCA", 0.0f, 63.0f, 0.0f);
        fl ("lagrate", "Lag Rate", "LAG", 0.0f, 63.0f, 0.0f, Fmt::LagTime);
        ch ("lagmode", "Lag Mode", "LAG", lists::lagModes(), 0);
        bo ("legato", "Legato Lag", "LAG", false);

        // ---- Matrix fixed modulation paths --------------------------------
        const char* fixedIds[] = { "fx_l1d1", "fx_l2pw1", "fx_l1d2", "fx_l2pw2", "fx_e1vcf", "fx_prvcf",
                                   "fx_velvca1", "fx_e2vca2", "fx_vele1", "fx_vele2", "fx_vele3",
                                   "fx_r1l1", "fx_r2l2", "fx_vellag", "fx_e3fm", "fx_prfm", "fx_prl1", "fx_kbl2" };
        const char* fixedNames[] = { "LFO1 > DCO1 Freq", "LFO2 > DCO1 PW", "LFO1 > DCO2 Freq", "LFO2 > DCO2 PW",
                                     "ENV1 > VCF Freq", "Pressure > VCF Freq", "Velocity > VCA1", "ENV2 > VCA2",
                                     "Velocity > ENV1 Amp", "Velocity > ENV2 Amp", "Velocity > ENV3 Amp",
                                     "RAMP1 > LFO1 Amp", "RAMP2 > LFO2 Amp", "Velocity > Lag Rate",
                                     "ENV3 > VCF FM", "Pressure > VCF FM", "Pressure > LFO1 Speed", "Keybd > LFO2 Speed" };
        const float fixedDefs[] = { 0, 0, 0, 0, 36, 0, 0, 63, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        for (int i = 0; i < pi::NumFixed; ++i)
            fl (fixedIds[i], fixedNames[i], "FIXED MODS", -63.0f, 63.0f, fixedDefs[i], Fmt::Signed);

        // ---- envelopes ----------------------------------------------------
        for (int n = 0; n < pi::numEnvs; ++n)
        {
            const juce::String p = "e" + juce::String (n + 1);
            const juce::String g = "ENV " + juce::String (n + 1);
            const bool amp = (n == 1);
            fl (p + "dly", g + " Delay", g, 0.0f, 63.0f, 0.0f, Fmt::Delay);
            fl (p + "atk", g + " Attack", g, 0.0f, 63.0f, 0.0f, Fmt::EnvTime);
            fl (p + "dcy", g + " Decay", g, 0.0f, 63.0f, amp ? 24.0f : 30.0f, Fmt::EnvTime);
            fl (p + "sus", g + " Sustain", g, 0.0f, 63.0f, amp ? 63.0f : 18.0f);
            fl (p + "rel", g + " Release", g, 0.0f, 63.0f, 22.0f, Fmt::EnvTime);
            fl (p + "amp", g + " Amplitude", g, 0.0f, 63.0f, 63.0f);
            ch (p + "trig", g + " Trigger", g, lists::envTrigs(), 0);
            bo (p + "reset", g + " Reset", g, false);
            ch (p + "mode", g + " Mode", g, lists::envModes(), 0);
            ch (p + "lfotrig", g + " Trigger Source", g, lists::envLfoTrig(), 0);
            bo (p + "gated", g + " Gated LFO Trigger", g, false);
        }

        // ---- LFOs ---------------------------------------------------------
        for (int n = 0; n < pi::numLfos; ++n)
        {
            const juce::String p = "l" + juce::String (n + 1);
            const juce::String g = "LFO " + juce::String (n + 1);
            fl (p + "spd", g + " Speed", g, 0.0f, 63.0f, n == 0 ? 36.0f : (n == 1 ? 22.0f : 30.0f), Fmt::LfoRate);
            ch (p + "wave", g + " Wave", g, lists::lfoWaves(), 0);
            ch (p + "trig", g + " Trigger", g, lists::lfoTrigs(), 0);
            fl (p + "retrig", g + " Retrigger Point", g, 0.0f, 31.0f, 0.0f);
            bo (p + "lag", g + " Lag", g, false);
            ch (p + "src", g + " Sample Source", g, lists::sources(), sKbd);
            fl (p + "amp", g + " Amplitude", g, 0.0f, 63.0f, 63.0f);
        }

        // ---- global vibrato ----------------------------------------------
        fl ("vibspd", "Vibrato Speed", "VIBRATO", 0.0f, 63.0f, 40.0f, Fmt::LfoRate);
        ch ("vibwave", "Vibrato Wave", "VIBRATO", lists::vibWaves(), 0);
        fl ("vibamp", "Vibrato Amount", "VIBRATO", 0.0f, 63.0f, 0.0f);
        fl ("vibwheel", "Vibrato by Mod Wheel", "VIBRATO", 0.0f, 63.0f, 24.0f);

        // ---- ramps --------------------------------------------------------
        for (int n = 0; n < pi::numRamps; ++n)
        {
            const juce::String p = "r" + juce::String (n + 1);
            const juce::String g = "RAMP " + juce::String (n + 1);
            fl (p + "rate", g + " Rate", g, 0.0f, 63.0f, 30.0f, Fmt::RampTime);
            ch (p + "trig", g + " Trigger", g, lists::rampTrigs(), 0);
        }

        // ---- tracking generators -----------------------------------------
        for (int n = 0; n < pi::numTracks; ++n)
        {
            const juce::String p = "t" + juce::String (n + 1);
            const juce::String g = "TRACK " + juce::String (n + 1);
            ch (p + "src", g + " Input", g, lists::sources(), sKbd);
            for (int k = 0; k < 5; ++k)
                fl (p + "p" + juce::String (k + 1), g + " Point " + juce::String (k + 1), g,
                    0.0f, 63.0f, (float) juce::roundToInt (k * 63.0f / 4.0f));
        }

        // ---- modulation matrix -------------------------------------------
        for (int n = 0; n < pi::numMods; ++n)
        {
            const juce::String p = "m" + juce::String (n + 1);
            const juce::String g = "MATRIX " + juce::String (n + 1);
            ch (p + "src", g + " Source", "MATRIX", lists::sources(), 0);
            fl (p + "amt", g + " Amount", "MATRIX", -63.0f, 63.0f, 0.0f, Fmt::Signed);
            ch (p + "dst", g + " Destination", "MATRIX", lists::dests(), 0);
        }

        jassert ((int) d.size() == pi::NumParams);
        return d;
    }();

    return defs;
}

inline int paramIndex (const juce::String& id)
{
    static const auto map = []
    {
        std::map<juce::String, int> m;
        const auto& d = paramDefs();
        for (int i = 0; i < (int) d.size(); ++i)
            m[d[(size_t) i].id] = i;
        return m;
    }();

    const auto it = map.find (id);
    return it == map.end() ? -1 : it->second;
}

// A patch is simply a full set of parameter values in hardware units.
struct Patch
{
    juce::String name { "INIT" };
    juce::String origin { "SUPER" };   // SUPER / MATRIX-6 / MATRIX-1000 / XPANDER
    std::vector<float> v;

    Patch()
    {
        const auto& d = paramDefs();
        v.resize (d.size());
        for (size_t i = 0; i < d.size(); ++i)
            v[i] = d[i].def;
    }

    float& operator[] (int i)       { return v[(size_t) i]; }
    float  operator[] (int i) const { return v[(size_t) i]; }
};
} // namespace smx
