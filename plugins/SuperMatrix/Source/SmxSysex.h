#pragma once

// ============================================================================
//  Super Matrix - Oberheim SysEx import
//
//  Matrix-6 / 6R / 1000 single patch ("F0 10 06 01 <num> <268 nibbles> <cs> F7",
//  275 bytes; also the Matrix-1000 edit-buffer form "F0 10 06 0D 00 ...").
//  134 data bytes, sent low nibble first; checksum = sum of the 134 bytes & 7F.
//  Byte order and field packing follow the Matrix-6 MIDI spec (ROM 2.13) as
//  implemented in Edisyn's Matrix-1000 editor (Apache 2.0).
//
//  Matrix-12 / Xpander single patch ("F0 10 02 01 00 <num> <196 pairs> F7",
//  399 bytes). Each value is a pair: low 7 bits, then bit 7 in the second
//  byte. Layout from Greg Baumont's XpanderSysEx.h spec (GPL; layout facts
//  only, no code copied) and checked against a known dump.
//
//  A bank file is simply many of these messages back to back; .mid files
//  carry them as SysEx events and are read with juce::MidiFile.
// ============================================================================

#include "SmxParams.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace smx::sysex
{
using Bytes = std::vector<juce::uint8>;

// ---------------------------------------------------------------------------
//  Splitting files into messages
// ---------------------------------------------------------------------------
inline std::vector<Bytes> splitMessages (const juce::uint8* data, size_t size)
{
    std::vector<Bytes> out;
    Bytes cur;
    bool in = false;
    for (size_t i = 0; i < size; ++i)
    {
        const auto b = data[i];
        if (b == 0xF0) { cur.clear(); cur.push_back (b); in = true; }
        else if (in)
        {
            cur.push_back (b);
            if (b == 0xF7) { out.push_back (cur); in = false; }
            else if (b > 0x7F) in = false;  // stray status byte: abandon the message
        }
    }
    return out;
}

inline std::vector<Bytes> messagesFromFile (const juce::File& f, juce::String& error)
{
    std::vector<Bytes> out;
    const auto ext = f.getFileExtension().toLowerCase();

    if (ext == ".mid" || ext == ".midi" || ext == ".smf")
    {
        juce::FileInputStream in (f);
        juce::MidiFile mf;
        if (! in.openedOk() || ! mf.readFrom (in))
        {
            error = "Could not read the MIDI file.";
            return out;
        }
        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            const auto* seq = mf.getTrack (t);
            for (const auto* ev : *seq)
            {
                const auto& m = ev->message;
                if (m.isSysEx())
                {
                    Bytes b;
                    b.push_back (0xF0);
                    const auto* d = m.getSysExData();
                    for (int i = 0; i < m.getSysExDataSize(); ++i) b.push_back (d[i]);
                    b.push_back (0xF7);
                    // Some files split one dump over several events: re-split defensively.
                    auto parts = splitMessages (b.data(), b.size());
                    out.insert (out.end(), parts.begin(), parts.end());
                }
            }
        }
        if (out.empty()) error = "The MIDI file has no SysEx data.";
        return out;
    }

    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb))
    {
        error = "Could not read the file.";
        return out;
    }
    out = splitMessages (static_cast<const juce::uint8*> (mb.getData()), mb.getSize());
    if (out.empty()) error = "No SysEx messages found in the file.";
    return out;
}

// ---------------------------------------------------------------------------
//  Source / destination translation tables
// ---------------------------------------------------------------------------
inline int matrixSource (int s)
{
    static const int t[] = { sOff, sEnv1, sEnv2, sEnv3, sLfo1, sLfo2, sVib, sRamp1, sRamp2, sKbd, sLag,
                             sTrk1, sGate, sVel, sRelVel, sPressure, sPed1, sPed2, sBend, sWheel, sLever3 };
    return (s >= 0 && s < (int) std::size (t)) ? t[s] : sOff;
}

inline int matrixDest (int d)
{
    static const int t[] = { dOff, dV1Freq, dV1Pw, dV1Shape, dV2Freq, dV2Pw, dV2Shape, dMix, dVcfFm, dVcfFreq,
                             dVcfRes, dVca1, dVca2,
                             dEnv1Dly, dEnv1Dly + 1, dEnv1Dly + 2, dEnv1Dly + 3, dEnv1Dly + 4,
                             dEnv1Dly + 5, dEnv1Dly + 6, dEnv1Dly + 7, dEnv1Dly + 8, dEnv1Dly + 9,
                             dEnv1Dly + 10, dEnv1Dly + 11, dEnv1Dly + 12, dEnv1Dly + 13, dEnv1Dly + 14,
                             dLfo1Spd, dLfo1Spd + 1, dLfo1Spd + 2, dLfo1Spd + 3, dLagRate };
    return (d >= 0 && d < (int) std::size (t)) ? t[d] : dOff;
}

inline int xpSource (int s)   // 0..26, anything above is an unused slot
{
    static const int t[] = { sKbd, sLag, sVel, sRelVel, sPressure, sTrk1, sTrk2, sTrk3,
                             sRamp1, sRamp2, sRamp3, sRamp4, sEnv1, sEnv2, sEnv3, sEnv4, sEnv5,
                             sPed1, sPed2, sLfo1, sLfo2, sLfo3, sLfo4, sLfo5, sVib, sBend, sWheel };
    return (s >= 0 && s < (int) std::size (t)) ? t[s] : sOff;
}

inline int xpDest (int d)     // 0..46
{
    if (d < 0 || d > 46) return dOff;
    static const int head[] = { dV1Freq, dV1Pw, dV1Vol, dV2Freq, dV2Pw, dV2Vol, dVcfFreq, dVcfRes, dVca1, dVca2 };
    if (d < 10) return head[d];
    if (d < 20) return dLfo1Spd + (d - 10);          // LFO1 SPD, LFO1 AMP, ... LFO5 AMP
    if (d < 45) return dEnv1Dly + (d - 20);          // ENV1 DLY..AMP ... ENV5
    return d == 45 ? dVcfFm : dLagRate;              // FM AMP, LAG SPD
}

// Oberheim 6-bit name: @A-Z[\]^_ space !"#... 0-9:;<=>?
inline juce::String decodeName (const int* c, int n)
{
    juce::String s;
    for (int i = 0; i < n; ++i)
    {
        int v = c[i] & 0x3F;
        if (v < 0x20) v += 0x40;
        s += juce::String::charToString ((juce::juce_wchar) v);
    }
    return s.trimEnd();
}

// ---------------------------------------------------------------------------
//  Matrix-6 / 6R / 1000
// ---------------------------------------------------------------------------
inline bool isMatrixPatch (const Bytes& m)
{
    return m.size() >= 275 && m[0] == 0xF0 && m[1] == 0x10 && m[2] == 0x06
        && (m[3] == 0x01 || m[3] == 0x0D);
}

// raw: 134 unpacked bytes (signed values as two's complement bytes)
inline void applyMatrix (const juce::uint8* raw, Patch& p)
{
    auto u = [raw] (int i, int bits) { return (int) (raw[i] & ((1 << bits) - 1)); };
    auto sg = [raw] (int i) { return (int) (juce::int8) raw[i]; };
    auto setF = [&p] (int idx, float v) { p[idx] = v; };

    p = Patch();   // start from neutral defaults: the Xpander-only sections stay inert
    for (int n = 0; n < pi::numMods; ++n) { p[pi::mod (n, pi::mSrc)] = 0; p[pi::mod (n, pi::mAmt)] = 0; p[pi::mod (n, pi::mDst)] = 0; }

    int nm[8];
    for (int i = 0; i < 8; ++i) nm[i] = raw[i];
    p.name = decodeName (nm, 8);
    if (p.name.startsWith ("BNK")) p.name = "ROM " + p.name.substring (3);
    p.origin = "MATRIX-6/1000";

    setF (pi::kbMode, (float) u (8, 2));

    // DCO 1
    setF (pi::vco (0, pi::vFreq), (float) u (9, 6));
    setF (pi::vco (0, pi::vShape), (float) u (10, 6));
    setF (pi::vco (0, pi::vPw), (float) u (11, 6));
    setF (pi::vco (0, pi::vBend), (float) (u (12, 2) & 1));
    setF (pi::vco (0, pi::vVib), (float) ((u (12, 2) >> 1) & 1));
    setF (pi::vco (0, pi::vPulse), (float) (u (13, 2) & 1));
    setF (pi::vco (0, pi::vWave), (float) ((u (13, 2) >> 1) & 1));
    setF (pi::vco (0, pi::vNoise), 0.0f);
    setF (pi::vco (0, pi::vDetune), 0.0f);
    setF (pi::vco (0, pi::vKbd), 1.0f);
    setF (pi::vco (0, pi::vLag), (float) (u (21, 2) & 1));
    setF (pi::vco (0, pi::vClick), (float) u (22, 1));

    // DCO 2
    setF (pi::vco (1, pi::vFreq), (float) u (14, 6));
    setF (pi::vco (1, pi::vShape), (float) u (15, 6));
    setF (pi::vco (1, pi::vPw), (float) u (16, 6));
    setF (pi::vco (1, pi::vBend), (float) (u (17, 2) & 1));
    setF (pi::vco (1, pi::vVib), (float) ((u (17, 2) >> 1) & 1));
    setF (pi::vco (1, pi::vPulse), (float) (u (18, 3) & 1));
    setF (pi::vco (1, pi::vWave), (float) ((u (18, 3) >> 1) & 1));
    setF (pi::vco (1, pi::vNoise), (float) ((u (18, 3) >> 2) & 1));
    setF (pi::vco (1, pi::vDetune), (float) juce::jlimit (-31, 31, sg (19)));
    setF (pi::vco (1, pi::vLag), (float) (u (23, 2) & 1));
    setF (pi::vco (1, pi::vKbd), (float) ((u (23, 2) >> 1) & 1));
    setF (pi::vco (1, pi::vClick), (float) u (24, 1));

    // MIX: 0 = DCO 2 only, 31 = centre, 63 = DCO 1 only (equal power)
    {
        const float mix = (float) u (20, 6) / 63.0f;
        setF (pi::vco (0, pi::vVol), 63.0f * std::sin (mix * juce::MathConstants<float>::halfPi));
        setF (pi::vco (1, pi::vVol), 63.0f * std::cos (mix * juce::MathConstants<float>::halfPi));
    }

    setF (pi::misc (pi::sync), (float) u (25, 2));
    setF (pi::misc (pi::syncDir), 0.0f);

    // VCF / VCA
    setF (pi::misc (pi::cutoff), (float) u (26, 7));
    setF (pi::misc (pi::res), (float) u (27, 6));
    setF (pi::misc (pi::fMode), 3.0f);  // CEM3396: 4-pole low-pass
    setF (pi::misc (pi::fBend), (float) (u (28, 2) & 1));
    setF (pi::misc (pi::fVib), (float) ((u (28, 2) >> 1) & 1));
    setF (pi::misc (pi::fLag), (float) (u (29, 2) & 1));
    setF (pi::misc (pi::fKbd), (float) ((u (29, 2) >> 1) & 1));
    setF (pi::misc (pi::fmAmt), (float) u (30, 6));
    setF (pi::misc (pi::fmRoute), 0.0f);
    setF (pi::misc (pi::vca1), (float) u (31, 6));
    setF (pi::misc (pi::vca2), 0.0f);

    // Portamento
    setF (pi::misc (pi::lagRate), (float) u (32, 6));
    {
        const int pm = u (33, 3);
        setF (pi::misc (pi::lagMode), (float) (pm == 0 ? 0 : (pm == 1 ? 1 : 2)));
    }
    setF (pi::misc (pi::legato), (float) u (34, 1));

    // LFO 1 / 2 (35..41, 42..48)
    for (int k = 0; k < 2; ++k)
    {
        const int b = 35 + 7 * k;
        setF (pi::lfo (k, pi::lSpd), (float) u (b, 6));
        setF (pi::lfo (k, pi::lTrig), (float) u (b + 1, 2));
        setF (pi::lfo (k, pi::lLag), (float) u (b + 2, 1));
        setF (pi::lfo (k, pi::lWave), (float) juce::jmin (6, u (b + 3, 3)));
        setF (pi::lfo (k, pi::lRetrig), (float) u (b + 4, 5));
        setF (pi::lfo (k, pi::lSrc), (float) matrixSource (u (b + 5, 5)));
        setF (pi::lfo (k, pi::lAmp), (float) u (b + 6, 6));
    }

    // ENV 1..3 (49.., 58.., 67..)
    for (int k = 0; k < 3; ++k)
    {
        const int b = 49 + 9 * k;
        const int trig = u (b, 3);
        setF (pi::env (k, pi::eReset), (float) (trig & 1));
        setF (pi::env (k, pi::eTrig), (float) ((trig >> 1) & 1));
        setF (pi::env (k, pi::eDly), (float) u (b + 1, 6));
        setF (pi::env (k, pi::eAtk), (float) u (b + 2, 6));
        setF (pi::env (k, pi::eDcy), (float) u (b + 3, 6));
        setF (pi::env (k, pi::eSus), (float) u (b + 4, 6));
        setF (pi::env (k, pi::eRel), (float) u (b + 5, 6));
        setF (pi::env (k, pi::eAmp), (float) u (b + 6, 6));
        const int lt = u (b + 7, 2);   // stored 0 = keys, 2 = LFO 1, 3 = gated LFO 1
        setF (pi::env (k, pi::eLfoTrig), lt >= 1 ? 1.0f : 0.0f);
        setF (pi::env (k, pi::eGated), lt == 3 ? 1.0f : 0.0f);
        setF (pi::env (k, pi::eMode), (float) u (b + 8, 2));
    }

    // Tracking generator
    setF (pi::track (0, pi::tSrc), (float) matrixSource (u (76, 5)));
    for (int k = 0; k < 5; ++k)
        setF (pi::track (0, pi::tP1 + k), (float) u (77 + k, 6));

    // Ramps
    for (int k = 0; k < 2; ++k)
    {
        setF (pi::ramp (k, pi::rRate), (float) u (82 + 2 * k, 6));
        setF (pi::ramp (k, pi::rTrig), (float) u (83 + 2 * k, 2));
    }

    // Dedicated modulation paths (86..103, same order as pi::FixedF)
    for (int k = 0; k < pi::NumFixed; ++k)
        setF (pi::fixed (k), (float) juce::jlimit (-63, 63, sg (86 + k)));

    // Matrix slots 1..10
    for (int k = 0; k < 10; ++k)
    {
        const int b = 104 + 3 * k;
        const int s = matrixSource (u (b, 5));
        const int d = matrixDest (u (b + 2, 6));
        const int a = juce::jlimit (-63, 63, sg (b + 1));
        const bool on = s != sOff && d != dOff;
        setF (pi::mod (k, pi::mSrc), on ? (float) s : 0.0f);
        setF (pi::mod (k, pi::mAmt), on ? (float) a : 0.0f);
        setF (pi::mod (k, pi::mDst), on ? (float) d : 0.0f);
    }
}

inline bool parseMatrix (const Bytes& m, Patch& p, int& number, bool& checksumOk)
{
    if (! isMatrixPatch (m)) return false;
    juce::uint8 raw[134];
    int sum = 0;
    for (int i = 0; i < 134; ++i)
    {
        const int lo = m[(size_t) (5 + 2 * i)] & 0x0F;
        const int hi = m[(size_t) (6 + 2 * i)] & 0x0F;
        raw[i] = (juce::uint8) ((hi << 4) | lo);
        sum += raw[i];
    }
    checksumOk = (sum & 0x7F) == (m[273] & 0x7F);
    number = m[3] == 0x0D ? -1 : (int) m[4];
    applyMatrix (raw, p);
    return true;
}

// Encoder (used by the tests and for Matrix export)
inline Bytes encodeMatrix (const juce::uint8* raw, int number)
{
    Bytes d (275, 0);
    d[0] = 0xF0; d[1] = 0x10; d[2] = 0x06; d[3] = 0x01; d[4] = (juce::uint8) (number & 0x7F);
    int sum = 0;
    for (int i = 0; i < 134; ++i)
    {
        d[(size_t) (5 + 2 * i)] = (juce::uint8) (raw[i] & 0x0F);
        d[(size_t) (6 + 2 * i)] = (juce::uint8) ((raw[i] >> 4) & 0x0F);
        sum += raw[i];
    }
    d[273] = (juce::uint8) (sum & 0x7F);
    d[274] = 0xF7;
    return d;
}

// ---------------------------------------------------------------------------
//  Matrix-12 / Xpander
// ---------------------------------------------------------------------------
inline bool isXpanderPatch (const Bytes& m)
{
    return m.size() >= 399 && m[0] == 0xF0 && m[1] == 0x10 && m[2] == 0x02 && m[3] == 0x01 && m[4] == 0x00;
}

inline void applyXpander (const int* v, Patch& p)   // v: 196 eight-bit values
{
    auto setF = [&p] (int idx, float x) { p[idx] = x; };
    auto u6 = [v] (int i) { return (float) (v[i] & 0x3F); };

    p = Patch();
    for (int k = 0; k < pi::NumFixed; ++k) p[pi::fixed (k)] = 0.0f;   // the Xpander has no hard-wired paths
    for (int n = 0; n < pi::numMods; ++n) { p[pi::mod (n, pi::mSrc)] = 0; p[pi::mod (n, pi::mAmt)] = 0; p[pi::mod (n, pi::mDst)] = 0; }

    p.name = decodeName (v + 188, 8);
    p.origin = "XPANDER/M12";

    bool sync = false;
    for (int o = 0; o < 2; ++o)
    {
        const int b = o * 6;
        setF (pi::vco (o, pi::vFreq), u6 (b));
        setF (pi::vco (o, pi::vDetune), (float) juce::jlimit (-31, 31, (int) (juce::int8) (v[b + 1] & 0xFF)));
        setF (pi::vco (o, pi::vPw), u6 (b + 2));
        setF (pi::vco (o, pi::vVol), u6 (b + 3));
        const int modf = v[b + 4];
        setF (pi::vco (o, pi::vKbd),  (float) ((modf >> 0) & 1));
        setF (pi::vco (o, pi::vLag),  (float) ((modf >> 1) & 1));
        setF (pi::vco (o, pi::vBend), (float) ((modf >> 2) & 1));
        setF (pi::vco (o, pi::vVib),  (float) ((modf >> 3) & 1));
        const int w = v[b + 5];
        const bool tri = (w & 0x01) != 0, saw = (w & 0x02) != 0;
        setF (pi::vco (o, pi::vWave), (tri || saw) ? 1.0f : 0.0f);
        setF (pi::vco (o, pi::vShape), tri && saw ? 31.0f : (tri ? 63.0f : 0.0f));
        setF (pi::vco (o, pi::vPulse), (w & 0x04) ? 1.0f : 0.0f);
        setF (pi::vco (o, pi::vNoise), (w & 0x10) ? 1.0f : 0.0f);
        setF (pi::vco (o, pi::vClick), 0.0f);
        if (o == 1 && (w & 0x08)) sync = true;
    }
    setF (pi::misc (pi::sync), sync ? 3.0f : 0.0f);
    setF (pi::misc (pi::syncDir), 1.0f);

    // VCF / VCA (12..17)
    setF (pi::misc (pi::cutoff), (float) (v[12] & 0x7F));
    setF (pi::misc (pi::res), u6 (13));
    setF (pi::misc (pi::fMode), (float) juce::jlimit (0, 14, v[14] & 0x0F));
    setF (pi::misc (pi::vca1), u6 (15));
    setF (pi::misc (pi::vca2), u6 (16));
    setF (pi::misc (pi::fKbd),  (float) ((v[17] >> 0) & 1));
    setF (pi::misc (pi::fLag),  (float) ((v[17] >> 1) & 1));
    setF (pi::misc (pi::fBend), (float) ((v[17] >> 2) & 1));
    setF (pi::misc (pi::fVib),  (float) ((v[17] >> 3) & 1));

    // FM / LAG (18..22)
    setF (pi::misc (pi::fmAmt), u6 (18));
    setF (pi::misc (pi::fmRoute), (v[19] & 1) ? 1.0f : 2.0f);   // 0: VCO1 freq (by VCO2), 1: VCF freq
    setF (pi::misc (pi::lagRate), u6 (21));
    {
        const int lm = v[22];
        setF (pi::misc (pi::legato), (float) (lm & 1));
        setF (pi::misc (pi::lagMode), (lm & 0x02) ? 2.0f : ((lm & 0x04) ? 1.0f : 0.0f));
    }

    // LFOs (23 + 7k): speed, retrig mode, lag, wave, retrig point, sample source, amp
    for (int k = 0; k < 5; ++k)
    {
        const int b = 23 + 7 * k;
        setF (pi::lfo (k, pi::lSpd), u6 (b));
        setF (pi::lfo (k, pi::lTrig), (float) (v[b + 1] & 3));
        setF (pi::lfo (k, pi::lLag), (float) (v[b + 2] & 1));
        setF (pi::lfo (k, pi::lWave), (float) juce::jlimit (0, 6, v[b + 3] & 7));
        setF (pi::lfo (k, pi::lRetrig), (float) ((v[b + 4] & 0x3F) / 2));
        setF (pi::lfo (k, pi::lSrc), (float) xpSource (v[b + 5] & 0x1F));
        setF (pi::lfo (k, pi::lAmp), u6 (b + 6));
    }

    // Envelopes (58 + 8k): flags, lfo trig, delay, attack, decay, sustain, release, amp
    for (int k = 0; k < 5; ++k)
    {
        const int b = 58 + 8 * k;
        const int fl = v[b];
        setF (pi::env (k, pi::eReset), (float) (fl & 0x01 ? 1 : 0));
        setF (pi::env (k, pi::eTrig), (float) (fl & 0x04 ? 1 : 0));
        setF (pi::env (k, pi::eGated), (float) (fl & 0x08 ? 1 : 0));
        setF (pi::env (k, pi::eLfoTrig), (fl & 0x20) ? (float) (juce::jlimit (0, 5, v[b + 1] & 7) + 1) : 0.0f);
        setF (pi::env (k, pi::eMode), (float) (((fl & 0x40) ? 1 : 0) | ((fl & 0x80) ? 2 : 0)));
        setF (pi::env (k, pi::eDly), u6 (b + 2));
        setF (pi::env (k, pi::eAtk), u6 (b + 3));
        setF (pi::env (k, pi::eDcy), u6 (b + 4));
        setF (pi::env (k, pi::eSus), u6 (b + 5));
        setF (pi::env (k, pi::eRel), u6 (b + 6));
        setF (pi::env (k, pi::eAmp), u6 (b + 7));
    }

    // Tracking generators (98 + 6k): input, 5 points
    for (int k = 0; k < 3; ++k)
    {
        const int b = 98 + 6 * k;
        setF (pi::track (k, pi::tSrc), (float) xpSource (v[b] & 0x1F));
        for (int q = 0; q < 5; ++q) setF (pi::track (k, pi::tP1 + q), u6 (b + 1 + q));
    }

    // Ramps (116 + 3k): rate, flags, lfo trig
    for (int k = 0; k < 4; ++k)
    {
        const int b = 116 + 3 * k;
        setF (pi::ramp (k, pi::rRate), u6 (b));
        const int fl = v[b + 1];
        const int t = (fl & 0x08) ? 1 : ((fl & 0x04) ? ((fl & 0x01) ? 3 : 2) : 0);
        setF (pi::ramp (k, pi::rTrig), (float) t);
    }

    // Modulation paths (128 + 3k): source, sign|magnitude|quantize, destination
    for (int k = 0; k < 20; ++k)
    {
        const int b = 128 + 3 * k;
        const int sRaw = v[b] & 0x7F;
        const int dRaw = v[b + 2] & 0x7F;
        if (sRaw > 26 || dRaw > 46) continue;
        const int mag = v[b + 1] & 0x3F;
        const int amt = (v[b + 1] & 0x40) ? -mag : mag;
        setF (pi::mod (k, pi::mSrc), (float) xpSource (sRaw));
        setF (pi::mod (k, pi::mAmt), (float) amt);
        setF (pi::mod (k, pi::mDst), (float) xpDest (dRaw));
    }
}

inline bool parseXpander (const Bytes& m, Patch& p, int& number)
{
    if (! isXpanderPatch (m)) return false;
    int v[196];
    for (int i = 0; i < 196; ++i)
        v[i] = (m[(size_t) (6 + 2 * i)] & 0x7F) | ((m[(size_t) (7 + 2 * i)] & 0x01) << 7);
    number = m[5];
    applyXpander (v, p);
    return true;
}

// ---------------------------------------------------------------------------
//  Whole-file import
// ---------------------------------------------------------------------------
struct ImportResult
{
    std::vector<Patch> patches;
    std::vector<int> numbers;
    int matrix = 0, xpander = 0, skipped = 0, badChecksum = 0;
    juce::String error;
};

inline ImportResult importMessages (const std::vector<Bytes>& msgs)
{
    ImportResult r;
    int bank = 0;
    for (const auto& m : msgs)
    {
        // Matrix-1000 bank select precedes bank dumps: F0 10 06 0A <bank> F7
        if (m.size() >= 6 && m[1] == 0x10 && m[2] == 0x06 && m[3] == 0x0A) { bank = m[4] % 10; continue; }

        Patch p;
        int num = -1;
        bool csOk = true;
        if (parseMatrix (m, p, num, csOk))
        {
            // Matrix-6 dumps end with an extra message numbered 100: not a patch.
            if (num > 99) { ++r.skipped; continue; }
            ++r.matrix;
            if (! csOk) ++r.badChecksum;
            r.patches.push_back (p);
            r.numbers.push_back (num < 0 ? -1 : bank * 100 + num);
        }
        else if (parseXpander (m, p, num))
        {
            ++r.xpander;
            r.patches.push_back (p);
            r.numbers.push_back (num);
        }
        else
            ++r.skipped;
    }
    if (r.patches.empty() && r.error.isEmpty())
        r.error = "No Matrix-6/1000 or Matrix-12/Xpander single patches found ("
                  + juce::String (r.skipped) + " other messages).";
    return r;
}

inline ImportResult importFile (const juce::File& f)
{
    juce::String err;
    auto msgs = messagesFromFile (f, err);
    if (msgs.empty()) { ImportResult r; r.error = err; return r; }
    return importMessages (msgs);
}
} // namespace smx::sysex
