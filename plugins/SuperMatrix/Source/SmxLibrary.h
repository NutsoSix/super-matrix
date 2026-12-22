#pragma once

// ============================================================================
//  Super Matrix - patch library (banks of up to 100 patches) + factory sounds
// ============================================================================

#include "SmxParams.h"
#include <juce_core/juce_core.h>

namespace smx
{
struct Bank
{
    juce::String name;
    juce::String kind;   // FACTORY / USER / IMPORT
    std::vector<Patch> patches;
};

// ---------------------------------------------------------------------------
//  Patch <-> text (only values that differ from the defaults are written)
// ---------------------------------------------------------------------------
inline juce::String patchToString (const Patch& p)
{
    const auto& d = paramDefs();
    juce::String s;
    for (size_t i = 0; i < d.size(); ++i)
        if (std::abs (p.v[i] - d[i].def) > 1.0e-4f)
            s << d[i].id << '=' << juce::String (p.v[i], 3) << ';';
    return s;
}

inline Patch patchFromString (const juce::String& s, const juce::String& name, const juce::String& origin)
{
    Patch p;
    p.name = name;
    p.origin = origin;
    const auto& d = paramDefs();
    for (const auto& tok : juce::StringArray::fromTokens (s, ";", ""))
    {
        const int eq = tok.indexOfChar ('=');
        if (eq <= 0) continue;
        const int idx = paramIndex (tok.substring (0, eq));
        if (idx >= 0)
            p[idx] = juce::jlimit (d[(size_t) idx].lo, d[(size_t) idx].hi, tok.substring (eq + 1).getFloatValue());
    }
    return p;
}

inline std::unique_ptr<juce::XmlElement> bankToXml (const Bank& b)
{
    auto x = std::make_unique<juce::XmlElement> ("BANK");
    x->setAttribute ("name", b.name);
    x->setAttribute ("kind", b.kind);
    for (const auto& p : b.patches)
    {
        auto* e = x->createNewChildElement ("P");
        e->setAttribute ("n", p.name);
        e->setAttribute ("o", p.origin);
        e->setAttribute ("v", patchToString (p));
    }
    return x;
}

inline Bank bankFromXml (const juce::XmlElement& x)
{
    Bank b;
    b.name = x.getStringAttribute ("name", "BANK");
    b.kind = x.getStringAttribute ("kind", "USER");
    for (auto* e : x.getChildWithTagNameIterator ("P"))
        b.patches.push_back (patchFromString (e->getStringAttribute ("v"), e->getStringAttribute ("n"), e->getStringAttribute ("o", "SUPER")));
    return b;
}

// ---------------------------------------------------------------------------
//  Factory bank - original Super Matrix sounds, each one shows off a part of
//  the architecture (Matrix fixed paths, Xpander filter modes, ramps, ...)
// ---------------------------------------------------------------------------
class PatchBuilder
{
public:
    explicit PatchBuilder (const char* name) { p.name = name; p.origin = "SUPER"; }
    PatchBuilder& set (const char* id, float v)
    {
        const int i = paramIndex (id);
        jassert (i >= 0);
        if (i >= 0) p[i] = v;
        return *this;
    }
    PatchBuilder& mod (int slot, int src, float amt, int dst)
    {
        p[pi::mod (slot, pi::mSrc)] = (float) src;
        p[pi::mod (slot, pi::mAmt)] = amt;
        p[pi::mod (slot, pi::mDst)] = (float) dst;
        return *this;
    }
    PatchBuilder& env (int n, float d, float a, float dc, float s, float r, float amp = 63.0f)
    {
        p[pi::env (n, pi::eDly)] = d; p[pi::env (n, pi::eAtk)] = a; p[pi::env (n, pi::eDcy)] = dc;
        p[pi::env (n, pi::eSus)] = s; p[pi::env (n, pi::eRel)] = r; p[pi::env (n, pi::eAmp)] = amp;
        return *this;
    }
    Patch p;
};

inline Bank factoryBank()
{
    Bank b;
    b.name = "SUPER FACTORY";
    b.kind = "FACTORY";
    // These were voiced with filter tracking centred on middle C; tracking now
    // runs from C1 (see the engine), so their cutoffs are 3 octaves lower here.
    auto add = [&b] (PatchBuilder& pb)
    {
        auto& v = pb.p[pi::misc (pi::cutoff)];
        if (pb.p[pi::misc (pi::fKbd)] > 0.5f) v = juce::jmax (0.0f, v - 36.0f);
        b.patches.push_back (pb.p);
    };

    { PatchBuilder x ("INIT"); add (x); }

    { PatchBuilder x ("BIG BRASS");
      x.set ("v2detune", 7).set ("cutoff", 38).set ("res", 6).set ("fx_e1vcf", 44).set ("drive", 22)
       .set ("l1spd", 34).set ("fx_l1d1", 1).set ("fx_l1d2", 1)
       .env (0, 0, 14, 30, 34, 22).env (1, 0, 6, 26, 56, 20).set ("fx_velvca1", 0)
       .mod (0, sVel, 18, dVcfFreq).mod (1, sWheel, 4, dV1Freq);
      add (x); }

    { PatchBuilder x ("OB STRINGS");
      x.set ("v1wave", 1).set ("v1pulse", 1).set ("v2pulse", 1).set ("v1pw", 24).set ("v2pw", 40).set ("v2detune", 9)
       .set ("cutoff", 76).set ("res", 3).set ("fx_e1vcf", 12).set ("fx_l2pw1", 14).set ("fx_l2pw2", -14)
       .set ("l2spd", 20).set ("spread", 46)
       .env (0, 0, 30, 34, 40, 34).env (1, 0, 28, 30, 60, 36);
      add (x); }

    { PatchBuilder x ("MATRIX BASS");
      x.set ("v1pulse", 1).set ("v1wave", 0).set ("v1pw", 22).set ("v2freq", 0).set ("v2detune", 3).set ("octave", -1)
       .set ("cutoff", 24).set ("res", 22).set ("fx_e1vcf", 48).set ("drive", 30).set ("poly", 0).set ("kbmode", 3)
       .env (0, 0, 0, 20, 4, 14).env (1, 0, 0, 30, 50, 10).set ("fx_velvca1", 20).set ("vca1", 44);
      add (x); }

    { PatchBuilder x ("XPANDER BELLS");
      x.set ("v1shape", 63).set ("v2shape", 63).set ("v2freq", 19).set ("fmroute", 2).set ("fmamt", 0)
       .set ("cutoff", 96).set ("fmode", 1).set ("res", 4)
       .env (2, 0, 0, 32, 0, 30).mod (0, sEnv3, 40, dVcfFm).mod (1, sVel, 20, dVcfFm)
       .env (1, 0, 0, 40, 0, 38).set ("e2mode", 0);
      add (x); }

    { PatchBuilder x ("SYNC SCREAMER");
      x.set ("sync", 3).set ("v1freq", 12).set ("v2vol", 18).set ("cutoff", 84).set ("res", 14)
       .set ("kbmode", 2).set ("univoices", 4).set ("unidetune", 20).set ("lagrate", 18).set ("legato", 1)
       .set ("v1lag", 1).set ("v2lag", 1).set ("flag", 1)
       .env (2, 0, 0, 36, 0, 26).mod (0, sEnv3, 30, dV1Freq).mod (1, sWheel, 20, dV1Freq)
       .set ("vibamp", 4).env (1, 0, 2, 30, 60, 18);
      add (x); }

    { PatchBuilder x ("PHASE CATHEDRAL");
      x.set ("v1pulse", 1).set ("v2pulse", 1).set ("v1pw", 28).set ("v2pw", 34).set ("v2detune", 11)
       .set ("fmode", 10).set ("cutoff", 64).set ("res", 26).set ("fx_e1vcf", 0)
       .set ("l3spd", 8).mod (0, sLfo3, 26, dVcfFreq).mod (1, sLfo2, 10, dV1Pw).set ("l2spd", 14)
       .env (1, 0, 34, 40, 63, 42).set ("spread", 60);
      add (x); }

    { PatchBuilder x ("NOTCH VOICES");
      x.set ("v2detune", 14).set ("fmode", 13).set ("cutoff", 72).set ("res", 30).set ("fx_e1vcf", 10)
       .set ("l1spd", 26).mod (0, sLfo1, 14, dVcfFreq).mod (1, sPressure, 20, dVcfFreq)
       .env (1, 0, 22, 30, 58, 30).set ("vibamp", 3);
      add (x); }

    { PatchBuilder x ("TRACKER KEYS");
      x.set ("v1pulse", 1).set ("v1wave", 0).set ("v1pw", 18).set ("cutoff", 40).set ("fkbd", 0).set ("res", 12)
       .set ("t1src", sKbd).set ("t1p1", 0).set ("t1p2", 40).set ("t1p3", 48).set ("t1p4", 52).set ("t1p5", 63)
       .mod (0, sTrk1, 60, dVcfFreq).set ("fx_e1vcf", 26)
       .env (0, 0, 0, 26, 10, 24).env (1, 0, 0, 34, 20, 26);
      add (x); }

    { PatchBuilder x ("RAMP VIBRATO LEAD");
      x.set ("v1freq", 12).set ("v2freq", 12).set ("v2detune", -6).set ("cutoff", 70).set ("res", 10)
       .set ("r1rate", 40).set ("fx_r1l1", 63).set ("l1amp", 0).set ("l1spd", 38).set ("fx_l1d1", 1).set ("fx_l1d2", 1)
       .set ("kbmode", 2).set ("univoices", 2).set ("lagrate", 12)
       .env (1, 0, 4, 30, 58, 20);
      add (x); }

    { PatchBuilder x ("UNISON MONSTER");
      x.set ("v2detune", 10).set ("kbmode", 2).set ("univoices", 8).set ("unidetune", 34).set ("poly", 4)
       .set ("cutoff", 58).set ("res", 16).set ("fx_e1vcf", 30).set ("drive", 40).set ("spread", 63)
       .env (0, 0, 0, 34, 24, 24).env (1, 0, 0, 30, 60, 22);
      add (x); }

    { PatchBuilder x ("S&H BUBBLES");
      x.set ("v1shape", 40).set ("fmode", 7).set ("cutoff", 62).set ("res", 44)
       .set ("l1wave", 6).set ("l1spd", 40).set ("l1src", sRandom).set ("l1trig", 0)
       .set ("l2wave", 4).set ("l2spd", 42)
       .mod (0, sLfo2, 28, dVcfFreq).env (1, 0, 0, 30, 58, 34).set ("spread", 63).set ("fx_e1vcf", 0);
      add (x); }

    { PatchBuilder x ("HOLLOW CLAV");
      x.set ("v1wave", 0).set ("v1pulse", 1).set ("v1pw", 10).set ("v2vol", 0).set ("fmode", 5).set ("cutoff", 60)
       .set ("res", 18).set ("fx_e1vcf", 40).env (0, 0, 0, 18, 0, 12).env (1, 0, 0, 24, 0, 14).set ("fx_velvca1", 26).set ("vca1", 40);
      add (x); }

    { PatchBuilder x ("DEEP SUB");
      x.set ("v1shape", 63).set ("v2shape", 63).set ("v2freq", 0).set ("v2detune", 2).set ("octave", -1)
       .set ("fmode", 1).set ("cutoff", 46).set ("res", 6).set ("fx_e1vcf", 18).set ("poly", 0)
       .env (1, 0, 2, 30, 63, 16);
      add (x); }

    { PatchBuilder x ("NOISE STORM");
      x.set ("v1wave", 0).set ("v2wave", 0).set ("v2noise", 1).set ("v1vol", 0).set ("v2vol", 50)
       .set ("fmode", 8).set ("cutoff", 50).set ("res", 40).set ("fx_e1vcf", 0)
       .set ("l1spd", 6).mod (0, sLfo1, 40, dVcfFreq).mod (1, sKbd, 63, dVcfFreq)
       .env (1, 0, 40, 40, 63, 44);
      add (x); }

    { PatchBuilder x ("SOFT FLUTE");
      x.set ("v1shape", 63).set ("v2wave", 0).set ("v2noise", 1).set ("v2vol", 7).set ("fmode", 1).set ("cutoff", 72)
       .set ("fx_e1vcf", 10).set ("vibamp", 6).set ("vibspd", 36).env (0, 4, 12, 30, 40, 20).env (1, 0, 12, 30, 58, 22)
       .mod (0, sPressure, 16, dVcfFreq);
      add (x); }

    { PatchBuilder x ("POLY SYNC STAB");
      x.set ("sync", 3).set ("v1freq", 19).set ("cutoff", 60).set ("res", 8).set ("fx_e1vcf", 34)
       .env (2, 0, 0, 24, 0, 20).mod (0, sEnv3, 18, dV1Freq).env (0, 0, 0, 24, 8, 20).env (1, 0, 0, 26, 30, 18);
      add (x); }

    { PatchBuilder x ("FIVE LFO DRONE");
      x.set ("v2freq", 7).set ("v2detune", 5).set ("v1pulse", 1).set ("fmode", 11).set ("cutoff", 70).set ("res", 20)
       .set ("l1spd", 6).set ("l2spd", 9).set ("l3spd", 13).set ("l4spd", 17).set ("l5spd", 4)
       .mod (0, sLfo1, 18, dVcfFreq).mod (1, sLfo2, 12, dV1Pw).mod (2, sLfo3, 8, dV2Freq)
       .mod (3, sLfo4, 20, dPan).mod (4, sLfo5, 14, dVcfRes).set ("fx_e1vcf", 0)
       .env (1, 0, 44, 40, 63, 48).set ("spread", 63);
      add (x); }

    { PatchBuilder x ("FM GROWL");
      x.set ("fmroute", 0).set ("fmamt", 22).set ("cutoff", 40).set ("res", 24).set ("fx_e1vcf", 36).set ("fx_e3fm", 30)
       .set ("drive", 44).set ("octave", -1).env (2, 0, 0, 30, 0, 20).env (0, 0, 0, 28, 10, 18).env (1, 0, 0, 30, 54, 14);
      add (x); }

    { PatchBuilder x ("LFO ENV PULSE");
      x.set ("v1pulse", 1).set ("v1wave", 0).set ("v2detune", 6).set ("cutoff", 34).set ("res", 26).set ("fx_e1vcf", 40)
       .set ("e1lfotrig", 1).set ("e1gated", 1).set ("l1spd", 42).set ("l1amp", 0).env (0, 0, 0, 16, 0, 10)
       .env (1, 0, 0, 30, 63, 24);
      add (x); }

    { PatchBuilder x ("SLOW MOTION PAD");
      x.set ("v2detune", 8).set ("v1shape", 20).set ("cutoff", 52).set ("res", 10).set ("fx_e1vcf", 20)
       .env (0, 10, 44, 46, 40, 46).env (1, 0, 40, 40, 63, 48).set ("r2rate", 50).mod (0, sRamp2, 18, dVcfFreq)
       .set ("analog", 30).set ("spread", 55);
      add (x); }

    return b;
}
} // namespace smx
