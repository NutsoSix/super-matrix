// Super Matrix tests: parameter model, SysEx import (Matrix-6/1000 + Xpander),
// engine stability for every factory patch / filter mode / key mode, state
// round trip, and an optional UI snapshot (--snapshot out.png).

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <set>

using namespace smx;

static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

static sysex::Bytes hexToBytes (const char* h)
{
    sysex::Bytes b;
    for (size_t i = 0; h[i] && h[i + 1]; i += 2)
        b.push_back ((juce::uint8) juce::String (juce::String::charToString (h[i]) + juce::String::charToString (h[i + 1])).getHexValue32());
    return b;
}

// Known Xpander single-patch dump ("WEIRDLFO", program 9), 399 bytes.
static const char* kXpanderSample =
    "f01002010009120000001f003f0001000400000000001f003f00010000000d00000001000000000001003f00000000000a0000000a00000001000400000014003f003000000000000200000013003f003000000000000000000000003f003000000000000000000000003f003000000000000000000000003f00210100001f0024003400000014003f002501000000000000220000001e003f0021010000000000000000000000003f00010100000000000000003f0000003f00010100000000000000003f0000003f00000000000f001f002f003f00000000000f001f002f003f00000000000f001f002f003f001f00000000001f00000000001f00000000001f00000000000c00340006000d003f00090013003f00000013003f000000130033000c0014003f00080000000f000a000e003f0007000c00360007000c0013000c001f0000003f001f0000003f001f0000003f001f0000003f001f0000003f001f0000003f001f0000003f001f0000003f001f0000003f001f0000003f00570045004900520044004c0046004f00f7";

// Builds a 134-byte Matrix patch with recognisable values.
static void makeMatrixRaw (juce::uint8* raw, const char* name)
{
    std::memset (raw, 0, 134);
    bool ended = false;                      // pad with spaces after the name ends; never read past its terminator
    for (int i = 0; i < 8; ++i)
    {
        ended = ended || name[i] == 0;
        int c = ended ? ' ' : name[i];
        raw[i] = (juce::uint8) (c & 0x3F);   // stored clipped to 6 bits
    }
    raw[8] = 2;     // unison
    raw[9] = 12;    // DCO1 freq
    raw[10] = 63;   // DCO1 shape = tri
    raw[11] = 31;
    raw[12] = 3;    // bend + vib
    raw[13] = 2;    // wave on, pulse off
    raw[14] = 24;
    raw[18] = 5;    // DCO2 noise + pulse
    raw[19] = (juce::uint8) (juce::int8) -9;   // detune
    raw[20] = 63;   // mix -> DCO1 only
    raw[25] = 3;    // hard sync
    raw[26] = 77;   // VCF freq
    raw[27] = 40;
    raw[29] = 2;    // VCF keyboard track
    raw[31] = 50;   // VCA1
    raw[32] = 20; raw[33] = 1; raw[34] = 1;
    raw[35] = 33; raw[38] = 6; raw[40] = 13; raw[41] = 55;   // LFO1: S&H of velocity
    raw[49] = 3;    // env1 multi + reset
    raw[50] = 1; raw[51] = 2; raw[52] = 30; raw[53] = 40; raw[54] = 20; raw[55] = 63;
    raw[56] = 3;    // gated LFO1 trigger
    raw[57] = 2;    // free run
    raw[58 + 5] = 50;  // env2 release
    raw[76] = 9;    // tracking: keyboard
    raw[77] = 0; raw[78] = 10; raw[79] = 20; raw[80] = 40; raw[81] = 63;
    raw[90] = 44;   // ENV1 > VCF
    raw[93] = 63;   // ENV2 > VCA2
    raw[86] = (juce::uint8) (juce::int8) -5;   // LFO1 > DCO1
    raw[104] = 5; raw[105] = (juce::uint8) (juce::int8) -20; raw[106] = 9;   // LFO2 -> VCF freq, -20
    raw[107] = 19; raw[108] = 30; raw[109] = 29;                               // mod wheel -> LFO1 amp
}

static void testParams()
{
    std::printf ("[1] parameter model\n");
    const auto& d = paramDefs();
    CHECK ((int) d.size() == pi::NumParams, "param count matches layout");
    std::set<juce::String> ids;
    for (const auto& p : d) ids.insert (p.id);
    CHECK (ids.size() == d.size(), "param IDs unique");
    CHECK (d[(size_t) pi::misc (pi::cutoff)].id == "cutoff", "cutoff index");
    CHECK (d[(size_t) pi::env (4, pi::eGated)].id == "e5gated", "env5 gated index");
    CHECK (d[(size_t) pi::mod (19, pi::mDst)].id == "m20dst", "last matrix slot index");
    CHECK (lists::sources().size() == NumSrc, "source list size");
    CHECK (lists::dests().size() == NumDst, "dest list size");
    CHECK (lists::filterModes().size() == 15, "15 filter modes");
    std::printf ("    %d parameters\n", (int) d.size());
}

static void testXpander()
{
    std::printf ("[2] Xpander / Matrix-12 import\n");
    auto b = hexToBytes (kXpanderSample);
    CHECK (b.size() == 399, "sample is 399 bytes");
    Patch p; int num = -1;
    CHECK (sysex::parseXpander (b, p, num), "parses");
    CHECK (num == 9, "program number 9");
    CHECK (p.name == "WEIRDLFO", ("name WEIRDLFO, got " + p.name).toRawUTF8());
    CHECK (p[pi::vco (0, pi::vFreq)] == 18.0f, "VCO1 freq 18");
    CHECK (p[pi::vco (0, pi::vPulse)] == 1.0f && p[pi::vco (0, pi::vWave)] == 0.0f, "VCO1 pulse only");
    CHECK (p[pi::vco (0, pi::vKbd)] == 1.0f, "VCO1 keyboard tracking flag");
    CHECK (p[pi::misc (pi::fMode)] == 1.0f, "VCF mode LP2");
    CHECK (p[pi::misc (pi::cutoff)] == 13.0f, "VCF freq 13");
    CHECK (p[pi::mod (0, pi::mSrc)] == (float) sEnv1 && p[pi::mod (0, pi::mDst)] == (float) dVcfFreq && p[pi::mod (0, pi::mAmt)] == 52.0f,
           "MOD1 ENV1 > VCF FREQ 52");
    CHECK (p[pi::mod (1, pi::mSrc)] == (float) sEnv2 && p[pi::mod (1, pi::mDst)] == (float) dVca2 && p[pi::mod (1, pi::mAmt)] == 63.0f,
           "MOD2 ENV2 > VCA2 63");
    CHECK (p[pi::mod (2, pi::mSrc)] == (float) sLfo1 && p[pi::mod (2, pi::mDst)] == (float) dV1Freq, "MOD3 LFO1 > VCO1 FREQ");
    CHECK (p[pi::mod (10, pi::mSrc)] == 0.0f, "unused slots stay off");
    CHECK (p[pi::fixed (pi::fxEnv2Vca2)] == 0.0f, "fixed paths cleared for Xpander");
    CHECK (p[pi::lfo (0, pi::lWave)] == 4.0f, "LFO1 random wave");
    CHECK (p[pi::env (1, pi::eReset)] == 1.0f && p[pi::env (1, pi::eTrig)] == 1.0f, "ENV2 flags reset+multi");
    CHECK (p[pi::env (0, pi::eMode)] == 2.0f, "ENV1 free run");
    CHECK (p.origin == "XPANDER/M12", "origin tag");
}

static void testMatrix()
{
    std::printf ("[3] Matrix-6/1000 import\n");
    juce::uint8 raw[134];
    makeMatrixRaw (raw, "LEAD 5");
    auto msg = sysex::encodeMatrix (raw, 47);
    CHECK (msg.size() == 275, "275 bytes");
    Patch p; int num = -1; bool cs = false;
    CHECK (sysex::parseMatrix (msg, p, num, cs), "parses");
    CHECK (cs, "checksum ok");
    CHECK (num == 47, "number 47");
    CHECK (p.name == "LEAD 5", ("name, got '" + p.name + "'").toRawUTF8());
    CHECK (p[pi::kbMode] == 2.0f, "unison");
    CHECK (p[pi::vco (0, pi::vFreq)] == 12.0f && p[pi::vco (0, pi::vShape)] == 63.0f, "DCO1 freq/shape");
    CHECK (p[pi::vco (0, pi::vBend)] == 1.0f && p[pi::vco (0, pi::vVib)] == 1.0f, "DCO1 bend+vib");
    CHECK (p[pi::vco (1, pi::vNoise)] == 1.0f && p[pi::vco (1, pi::vPulse)] == 1.0f && p[pi::vco (1, pi::vWave)] == 0.0f, "DCO2 noise+pulse");
    CHECK (p[pi::vco (1, pi::vDetune)] == -9.0f, "signed detune");
    CHECK (p[pi::vco (0, pi::vVol)] > 62.0f && p[pi::vco (1, pi::vVol)] < 0.5f, "MIX 63 = DCO1 only");
    CHECK (p[pi::misc (pi::sync)] == 3.0f, "hard sync");
    CHECK (p[pi::misc (pi::cutoff)] == 77.0f && p[pi::misc (pi::res)] == 40.0f, "VCF");
    CHECK (p[pi::misc (pi::fKbd)] == 1.0f, "VCF keytrack bit");
    CHECK (p[pi::misc (pi::fMode)] == 3.0f, "LP4 for Matrix");
    CHECK (p[pi::misc (pi::lagMode)] == 1.0f && p[pi::misc (pi::legato)] == 1.0f, "portamento mode/legato");
    CHECK (p[pi::lfo (0, pi::lWave)] == 6.0f && p[pi::lfo (0, pi::lSrc)] == (float) sVel, "LFO1 S&H of velocity");
    CHECK (p[pi::env (0, pi::eReset)] == 1.0f && p[pi::env (0, pi::eTrig)] == 1.0f, "ENV1 multi+reset");
    CHECK (p[pi::env (0, pi::eLfoTrig)] == 1.0f && p[pi::env (0, pi::eGated)] == 1.0f, "ENV1 gated LFO1 trigger");
    CHECK (p[pi::env (0, pi::eMode)] == 2.0f, "ENV1 free run");
    CHECK (p[pi::env (1, pi::eRel)] == 50.0f, "ENV2 release");
    CHECK (p[pi::track (0, pi::tSrc)] == (float) sKbd && p[pi::track (0, pi::tP4)] == 40.0f, "tracking generator");
    CHECK (p[pi::fixed (pi::fxEnv1Vcf)] == 44.0f && p[pi::fixed (pi::fxEnv2Vca2)] == 63.0f, "fixed paths");
    CHECK (p[pi::fixed (pi::fxLfo1Dco1)] == -5.0f, "signed fixed path");
    CHECK (p[pi::mod (0, pi::mSrc)] == (float) sLfo2 && p[pi::mod (0, pi::mAmt)] == -20.0f && p[pi::mod (0, pi::mDst)] == (float) dVcfFreq,
           "matrix slot 1");
    CHECK (p[pi::mod (1, pi::mSrc)] == (float) sWheel && p[pi::mod (1, pi::mDst)] == (float) (dLfo1Spd + 1), "matrix slot 2 > LFO1 AMP");

    // corrupt checksum is reported, still loads
    auto bad = msg; bad[273] ^= 0x11;
    CHECK (sysex::parseMatrix (bad, p, num, cs) && ! cs, "bad checksum flagged");
}

static void testFiles()
{
    std::printf ("[4] bank files (.syx with junk, .mid)\n");
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperMatrixTests");
    dir.createDirectory();

    sysex::Bytes all;
    const sysex::Bytes junk { 0xF0, 0x41, 0x10, 0x42, 0x12, 0x00, 0xF7, 0x55 };
    all.insert (all.end(), junk.begin(), junk.end());
    for (int i = 0; i < 120; ++i)
    {
        juce::uint8 raw[134];
        makeMatrixRaw (raw, ("PATCH" + juce::String (i)).toRawUTF8());
        auto m = sysex::encodeMatrix (raw, i % 100);
        all.insert (all.end(), m.begin(), m.end());
    }
    auto xp = hexToBytes (kXpanderSample);
    all.insert (all.end(), xp.begin(), xp.end());

    auto syx = dir.getChildFile ("bank.syx");
    syx.replaceWithData (all.data(), all.size());
    auto r = sysex::importFile (syx);
    CHECK (r.matrix == 120 && r.xpander == 1, "120 Matrix + 1 Xpander found");
    CHECK (r.skipped == 1, "foreign message skipped");

    juce::MidiMessageSequence seq;
    double t = 0.0;
    for (int i = 0; i < 3; ++i)
    {
        juce::uint8 raw[134];
        makeMatrixRaw (raw, "MIDFILE");
        auto m = sysex::encodeMatrix (raw, i);
        seq.addEvent (juce::MidiMessage::createSysExMessage (m.data() + 1, (int) m.size() - 2), t);
        t += 100.0;
    }
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (96);
    mf.addTrack (seq);
    auto mid = dir.getChildFile ("bank.mid");
    mid.deleteFile();
    {
        juce::FileOutputStream os (mid);
        mf.writeTo (os);
    }
    auto r2 = sysex::importFile (mid);
    CHECK (r2.matrix == 3, "3 patches from .mid");

    SuperMatrixProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    const int before = proc.numBanks();
    const auto msg = proc.importFile (syx);
    std::printf ("    %s\n", msg.toRawUTF8());
    CHECK (proc.numBanks() == before + 2, "121 patches split into 2 banks");
    CHECK (proc.getPatchName() == "PATCH0", "first imported patch selected");

    // Host program list: fixed size, so patches past the factory bank's count
    // are reachable (hosts clamp to the count they read at load).
    CHECK (proc.getNumPrograms() == 100, "100 programs, whatever the bank");
    proc.setCurrentProgram (57);
    CHECK (proc.getCurrentProgram() == 57 && proc.getPatchName() == "PATCH57", "program 57 of an imported bank");
    proc.selectPatch (proc.getCurrentBank() + 1, 0);   // second bank: 21 patches
    proc.setCurrentProgram (40);
    CHECK (proc.getCurrentProgram() == 0, "empty slot ignored");
    proc.selectPatch (proc.getCurrentBank() - 1, 0);

    // state round trip keeps imported banks and edits
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    SuperMatrixProcessor proc2;
    proc2.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (proc2.numBanks() == proc.numBanks(), "library restored");
    CHECK (proc2.getPatchName() == proc.getPatchName(), "patch name restored");
    CHECK (std::abs (proc2.capturePatch()[pi::misc (pi::cutoff)] - 77.0f) < 0.01f, "parameters restored");
    dir.deleteRecursively();
}

struct RenderStats { float peak = 0.0f; double rms = 0.0; bool finite = true; int voicesAfter = 0; };

static RenderStats renderPatch (SuperMatrixProcessor& proc, const Patch& p, std::vector<int> notes, double seconds = 1.5, double releaseAt = 0.8)
{
    proc.applyPatch (p);
    proc.prepareToPlay (48000.0, 256);
    RenderStats st;
    juce::AudioBuffer<float> buf (2, 256);
    const int blocks = (int) (seconds * 48000.0 / 256.0);
    const int relBlock = (int) (releaseAt * 48000.0 / 256.0);
    double sum = 0.0; long n = 0;
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0) for (int nt : notes) midi.addEvent (juce::MidiMessage::noteOn (1, nt, (juce::uint8) 100), 0);
        if (b == relBlock) for (int nt : notes) midi.addEvent (juce::MidiMessage::noteOff (1, nt), 10);
        proc.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 256; ++i)
            {
                const float v = buf.getSample (c, i);
                if (! std::isfinite (v)) st.finite = false;
                st.peak = juce::jmax (st.peak, std::abs (v));
                sum += (double) v * v; ++n;
            }
    }
    st.rms = std::sqrt (sum / (double) juce::jmax (1L, n));
    st.voicesAfter = proc.engine.activeCount();
    return st;
}

static void testFactory()
{
    std::printf ("[5] factory patches render\n");
    SuperMatrixProcessor proc;
    const auto bank = factoryBank();
    for (const auto& p : bank.patches)
    {
        auto st = renderPatch (proc, p, { 48, 55, 60, 64 }, 6.0, 1.0);
        std::printf ("    %-18s peak %.3f rms %.4f  voices left %d\n", p.name.toRawUTF8(), st.peak, st.rms, st.voicesAfter);
        CHECK (st.finite, ("finite: " + p.name).toRawUTF8());
        CHECK (st.peak > 0.01f, ("audible: " + p.name).toRawUTF8());
        CHECK (st.peak <= 1.0f, ("no overs: " + p.name).toRawUTF8());
    }
}

static void testFilterModesAndKeyModes()
{
    std::printf ("[6] 15 filter modes at full resonance, key modes, sync, FM\n");
    SuperMatrixProcessor proc;
    for (int m = 0; m < 15; ++m)
    {
        Patch p;
        p[pi::misc (pi::fMode)] = (float) m;
        p[pi::misc (pi::res)] = 63.0f;
        p[pi::misc (pi::cutoff)] = 90.0f;
        p[pi::drive] = 63.0f;
        auto st = renderPatch (proc, p, { 36, 60, 84 }, 1.0, 0.5);
        CHECK (st.finite && st.peak <= 1.0f, ("filter mode stable " + juce::String (m)).toRawUTF8());
        CHECK (st.peak > 0.001f, ("filter mode passes signal " + juce::String (m)).toRawUTF8());
    }
    for (int k = 0; k < 4; ++k)
    {
        Patch p;
        p[pi::kbMode] = (float) k;
        p[pi::poly] = 4.0f;
        p[pi::misc (pi::sync)] = 3.0f;
        p[pi::misc (pi::fmRoute)] = (float) (k % 3);
        p[pi::misc (pi::fmAmt)] = 40.0f;
        auto st = renderPatch (proc, p, { 40, 47, 52, 59, 64, 71, 76 }, 1.0, 0.5);
        CHECK (st.finite && st.peak > 0.01f, ("key mode " + juce::String (k)).toRawUTF8());
    }
    // voices end after release
    {
        Patch p;
        auto st = renderPatch (proc, p, { 60 }, 3.0, 0.3);
        CHECK (st.voicesAfter == 0, "voice frees after release");
    }
}

static void testCpu()
{
    std::printf ("[7] 32-voice load\n");
    SuperMatrixProcessor proc;
    Patch p = factoryBank().patches[2];
    p[pi::poly] = 4.0f;
    for (int m = 0; m < 20; ++m) { p[pi::mod (m, pi::mSrc)] = (float) (1 + m % 20); p[pi::mod (m, pi::mAmt)] = 5.0f; p[pi::mod (m, pi::mDst)] = (float) (1 + m * 2); }
    proc.applyPatch (p);
    proc.prepareToPlay (48000.0, 256);
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    for (int n = 0; n < 32; ++n) midi.addEvent (juce::MidiMessage::noteOn (1, 30 + n * 2, (juce::uint8) 90), 0);
    proc.processBlock (buf, midi);
    midi.clear();
    const int blocks = 400;
    const auto t0 = juce::Time::getHighResolutionTicks();
    for (int b = 0; b < blocks; ++b) proc.processBlock (buf, midi);
    const double sec = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    const double rt = (blocks * 256.0 / 48000.0);
    std::printf ("    32 voices, 20 mod paths: %.1f%% of one core (%.3f ms per 256-sample block)\n", 100.0 * sec / rt, sec * 1000.0 / blocks);
    CHECK (proc.engine.activeCount() == 32, "32 voices sounding");
}

// REF SYS (0.3.0): off by default; on: close level, a changed sound, no latency, Mix 0 = dry. Global: a patch
// change keeps it, a knob turn on it does not mark the patch edited; saved with the session.
static void testRefSys()
{
    std::printf ("[8] REF SYS\n");
    auto set = [] (SuperMatrixProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    auto render = [] (SuperMatrixProcessor& p, std::vector<float>& out)
    {
        p.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buf (2, 256);
        out.clear();
        double sum = 0.0;
        for (int b = 0; b < 150; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0) for (int nt : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, nt, (juce::uint8) 100), 0);
            p.processBlock (buf, midi);
            for (int i = 0; i < 256; ++i) { out.push_back (buf.getSample (0, i)); sum += (double) buf.getSample (0, i) * buf.getSample (0, i) + (double) buf.getSample (1, i) * buf.getSample (1, i); }
        }
        return std::sqrt (sum / (2.0 * 150 * 256));
    };
    auto maxDiff = [] (const std::vector<float>& a, const std::vector<float>& b)
    { float d = 0.0f; for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) d = std::max (d, std::abs (a[i] - b[i])); return d; };
    auto first = [] (const std::vector<float>& a) { for (size_t i = 0; i < a.size(); ++i) if (std::abs (a[i]) > 1e-5f) return (int) i; return -1; };
    const auto patch = factoryBank().patches[2];
    auto make = [&] (std::function<void (SuperMatrixProcessor&)> f) { auto p = std::make_unique<SuperMatrixProcessor>(); p->applyPatch (patch); set (*p, "analog", 0.0f); if (f) f (*p); return p; };
    std::vector<float> dry, dry2, wet, mix0;
    auto a = make ({}); const double rDry = render (*a, dry);
    auto a2 = make ({}); render (*a2, dry2);
    auto b = make ([&] (SuperMatrixProcessor& p) { set (p, "refon", 1.0f); }); const double rWet = render (*b, wet);
    auto c = make ([&] (SuperMatrixProcessor& p) { set (p, "refon", 1.0f); set (p, "refmix", 0.0f); }); render (*c, mix0);
    const float base = maxDiff (dry, dry2);
    const double db = juce::Decibels::gainToDecibels (rWet / std::max (1e-9, rDry));
    std::printf ("    level %+.2f dB, change %.4f, instance baseline %.6f\n", db, maxDiff (wet, dry), base);
    CHECK (std::abs (db) < 3.0, "REF SYS on: level within 3 dB of dry");
    CHECK (maxDiff (wet, dry) > 10.0f * base + 1e-3f, "REF SYS on: the sound changes");
    CHECK (first (wet) == first (dry) && first (dry) >= 0, "REF SYS adds no latency");
    CHECK (maxDiff (mix0, dry) <= 1.5f * base + 1e-6f, "REF SYS Mix 0 = the dry output");

    SuperMatrixProcessor p;
    set (p, "refon", 1.0f); set (p, "refroom", 80.0f);
    p.selectPatch (0, 5);
    CHECK (p.apvts.getRawParameterValue ("refon")->load() > 0.5f && std::abs (p.apvts.getRawParameterValue ("refroom")->load() - 80.0f) < 0.01f,
           "REF SYS is global: a patch change keeps it");
    CHECK (! p.isEdited(), "REF SYS settings do not mark the patch edited");
    CHECK (p.capturePatch().v.size() == (size_t) pi::NumParams, "REF SYS is not part of a patch");
    juce::MemoryBlock st; p.getStateInformation (st);
    SuperMatrixProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
    CHECK (q.apvts.getRawParameterValue ("refon")->load() > 0.5f && std::abs (q.apvts.getRawParameterValue ("refroom")->load() - 80.0f) < 0.01f,
           "REF SYS settings are saved with the session");
    CHECK (p.getParameters().size() == pi::NumParams + 6, "five REF SYS host parameters and PER-NOTE after the patch table");
    CHECK (p.apvts.getParameter ("refwall")->getText (1.0f, 20) == "+5.0 dB" && p.apvts.getParameter ("refstage")->getText (0.5f, 20) == "x1.10", "REF SYS value text");
}

// Fine velocity and per-note pitch / pressure / timbre (0.4.0).
static void testNoteDetail()
{
    std::printf ("[9] Note detail\n");
    namespace nd = notedetail;
    auto set = [] (SuperMatrixProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    // one voice, one plain oscillator, no drift: pitch and level can be measured
    auto make = [&] (bool perNote)
    {
        auto p = std::make_unique<SuperMatrixProcessor>();
        for (auto kv : std::initializer_list<std::pair<const char*, float>> { { "analog", 0.0f }, { "spread", 0.0f }, { "v2vol", 0.0f }, { "v1vol", 63.0f }, { "cutoff", 127.0f }, { "res", 0.0f }, { "drive", 0.0f } })
            set (*p, kv.first, kv.second);
        set (*p, "pernote", perNote ? 1.0f : 0.0f);
        p->prepareToPlay (48000.0, 256);
        return p;
    };
    using Fill = std::function<void (int, juce::MidiBuffer&)>;
    auto run = [] (SuperMatrixProcessor& p, int blocks, const Fill& f)
    {
        juce::AudioBuffer<float> buf (2, 256);
        std::vector<float> out;
        for (int b = 0; b < blocks; ++b) { juce::MidiBuffer m; f (b, m); p.processBlock (buf, m); out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + 256); }
        return out;
    };
    // energy at a frequency over the last n samples (Goertzel, Hann window)
    auto tone = [] (const std::vector<float>& x, double midiNote, int n = 24000)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * 440.0 * std::pow (2.0, (midiNote - 69.0) / 12.0) / 48000.0;
        double re = 0, im = 0; const size_t s = x.size() - (size_t) n;
        for (int i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / n); re += h * x[s + (size_t) i] * std::cos (w * i); im += h * x[s + (size_t) i] * std::sin (w * i); }
        return std::sqrt (re * re + im * im) / n;
    };
    auto on = [] (juce::MidiBuffer& m, int ch, int note, int vel = 100) { m.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel), 0); };

    // --- the messages
    {
        juce::MidiBuffer b; nd::Reader r; juce::Optional<nd::Expression> e;
        nd::write (b, 0, nd::noteVelocity, nd::quantise (0.7001)); nd::write (b, 0, nd::noteId, 1234567);
        nd::write (b, 0, nd::noteTuning, nd::quantise (nd::semisToUnit (-0.5)));
        int n = 0; bool inlineSize = true;
        for (auto m : b) { inlineSize = inlineSize && m.numBytes == 8; if (r.read (m.data, m.numBytes, e) && ! e.hasValue()) ++n; }
        const auto note = r.take (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 89));
        CHECK (n == 3 && inlineSize, "detail messages are read back, 8 bytes each");
        CHECK (std::abs (note.velocity - 0.7001f) < 1.0e-6f && note.fine && note.id == 1234567 && std::abs (note.tuning + 0.5f) < 1.0e-5f, "velocity, id and tuning survive");
        const auto next = r.take (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 89));
        CHECK (next.velocity == 89.0f / 127.0f && ! next.fine && next.id == -1 && next.tuning == 0.0f, "details belong to one note only");
        r.velocityPrefix (1, 64);
        const auto hr = r.take (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 89));
        CHECK (hr.velocity > 89.0f / 127.0f && hr.velocity < 90.0f / 127.0f && hr.fine, "CC 88 (MIDI 1.0 high resolution velocity) lands between two steps");
        r.velocityPrefix (1, 0);
        CHECK (r.take (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 89)).velocity == 89.0f / 127.0f, "CC 88 = 0 changes nothing");
        CHECK (nd::isSevenBit (89.0 / 127.0) && ! nd::isSevenBit (89.4 / 127.0) && nd::unitToSemis (nd::toUnit (nd::quantise (0.5))) == 0.0f, "MIDI 1.0 velocities and centre tuning stay exact");
        const juce::uint8 foreign[8] { 0xf0, 0x7e, 0x50, 0, 0, 0, 0, 0xf7 };
        CHECK (! r.read (foreign, 8, e), "other SysEx is left alone");
    }

    // --- velocity: 200 steps between two MIDI 1.0 values all sound different, in order
    {
        std::vector<double> lv;
        for (int i = 0; i <= 8; ++i)
        {
            auto p = make (false); set (*p, "fx_velvca1", 63.0f); set (*p, "vca1", 0.0f);
            auto x = run (*p, 40, [&] (int b, juce::MidiBuffer& m) { if (b == 0) { if (i > 0 && i < 8) nd::write (m, 0, nd::noteVelocity, nd::quantise ((64.0 + i / 8.0) / 127.0)); on (m, 1, 60, i == 8 ? 65 : 64); } });
            double s = 0; for (size_t k = x.size() - 4800; k < x.size(); ++k) s += (double) x[k] * x[k];
            lv.push_back (s);
        }
        bool rising = true; for (size_t i = 1; i < lv.size(); ++i) rising = rising && lv[i] > lv[i - 1];
        CHECK (rising, "seven levels between velocity 64 and 65, each louder than the last");
    }

    // --- PER-NOTE off: channels and poly pressure act on everything, as before
    {
        auto p = make (false);
        auto x = run (*p, 160, [&] (int b, juce::MidiBuffer& m) { if (b == 0) { on (m, 2, 60); on (m, 3, 67); m.addEvent (juce::MidiMessage::pitchWheel (2, 16383), 1); } });
        CHECK (tone (x, 62) > 20.0 * tone (x, 60) && tone (x, 69) > 20.0 * tone (x, 67), "off: a bend on any channel moves all notes by BEND");
    }
    // --- PER-NOTE on, MPE
    {
        auto p = make (true);
        auto x = run (*p, 160, [&] (int b, juce::MidiBuffer& m)
        {
            if (b == 0) { on (m, 2, 60); on (m, 3, 67); }
            if (b == 4) m.addEvent (juce::MidiMessage::pitchWheel (2, 8192 + 8192 * 3 / 48), 0);
        });
        CHECK (tone (x, 63) > 20.0 * tone (x, 60), "MPE: the bent note moves 3 semitones (range 48)");
        CHECK (tone (x, 67) > 20.0 * tone (x, 70), "MPE: the other note stays");
        run (*p, 1, [&] (int, juce::MidiBuffer& m) { m.addEvent (juce::MidiMessage::noteOff (2, 67), 0); });
        x = run (*p, 120, [] (int, juce::MidiBuffer&) {});
        CHECK (tone (x, 67) > 1.0e-3, "MPE: a note off on another channel does not end the note");
        x = run (*p, 400, [&] (int b, juce::MidiBuffer& m) { if (b == 0) { m.addEvent (juce::MidiMessage::noteOff (2, 60), 0); m.addEvent (juce::MidiMessage::noteOff (3, 67), 0); } });
        CHECK (p->engine.activeCount() == 0, "MPE: every note ends");
        x = run (*p, 160, [&] (int b, juce::MidiBuffer& m) { if (b == 0) { on (m, 1, 60); on (m, 2, 67); m.addEvent (juce::MidiMessage::pitchWheel (2, 8192), 0); m.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0); } });
        CHECK (tone (x, 62) > 20.0 * tone (x, 60) && tone (x, 69) > 20.0 * tone (x, 67), "MPE: channel 1 bends the whole synth");
    }
    {
        auto p = make (true);      // same key on two channels, sustain pedal
        run (*p, 8, [&] (int b, juce::MidiBuffer& m)
        {
            if (b == 0) { on (m, 2, 60); on (m, 3, 60); m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 1); }
            if (b == 4) { m.addEvent (juce::MidiMessage::noteOff (2, 60), 0); m.addEvent (juce::MidiMessage::noteOff (3, 60), 0); }
        });
        CHECK (p->engine.activeCount() == 2, "MPE: one key on two channels = two voices, held by the pedal");
        run (*p, 400, [&] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0); });
        CHECK (p->engine.activeCount() == 0, "MPE: pedal up ends both");
    }
    // --- PER-NOTE on, VST3 note expression by note id
    {
        auto p = make (true);
        auto x = run (*p, 160, [&] (int b, juce::MidiBuffer& m)
        {
            if (b == 0) { nd::write (m, 0, nd::noteId, 11); on (m, 1, 60); nd::write (m, 0, nd::noteId, 12); on (m, 1, 67); }
            if (b == 4) { nd::write (m, 0, nd::targetId, 12); nd::write (m, 0, nd::exprTuning, nd::quantise (nd::semisToUnit (-2.0))); }
        });
        CHECK (tone (x, 65) > 20.0 * tone (x, 67) && tone (x, 60) > 20.0 * tone (x, 58), "note expression: tuning moves the note with that id only");
    }
    for (int way = 0; way < 2; ++way)      // pressure to the filter: poly aftertouch, then note expression
    {
        auto level = [&] (bool press, bool other)
        {
            auto p = make (true); set (*p, "cutoff", 20.0f); set (*p, "fx_prvcf", 63.0f);
            auto x = run (*p, 160, [&] (int b, juce::MidiBuffer& m)
            {
                if (b == 0) { nd::write (m, 0, nd::noteId, 5); on (m, 1, 60); }
                if (b == 4 && press)
                {
                    if (way == 0) m.addEvent (juce::MidiMessage::aftertouchChange (1, other ? 61 : 60, 127), 0);
                    else { nd::write (m, 0, nd::targetId, other ? 6 : 5); nd::write (m, 0, nd::exprPressure, nd::quantise (1.0)); }
                }
            });
            return tone (x, 60 + 24);
        };
        const double none = level (false, false), mine = level (true, false), others = level (true, true);
        CHECK (mine > 3.0 * none && std::abs (others - none) < 0.02 * none, way == 0 ? "poly aftertouch opens its own note's filter only" : "note expression: pressure reaches its own note only");
    }
    {
        SuperMatrixProcessor p; juce::MemoryBlock st;
        CHECK (p.apvts.getRawParameterValue ("pernote")->load() < 0.5f, "PER-NOTE starts off");
        set (p, "pernote", 1.0f); p.selectPatch (0, 3); p.getStateInformation (st);
        SuperMatrixProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
        CHECK (q.apvts.getRawParameterValue ("pernote")->load() > 0.5f && ! p.isEdited(), "PER-NOTE is saved with the session, not the patch");
    }
}

static void snapshot (const juce::File& out)
{
    juce::ScopedJuceInitialiser_GUI gui;
    SuperMatrixProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (SuperMatrixEditor::kW, SuperMatrixEditor::kH);
    // a few notes so the scope and voice LEDs show something
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    for (int n : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
    proc.selectPatch (0, 2);
    if (out.getFileName().containsIgnoreCase ("refsys"))
        if (auto* q = proc.apvts.getParameter ("refon")) q->setValueNotifyingHost (1.0f);
    proc.processBlock (buf, midi);
    midi.clear();
    for (int i = 0; i < 20; ++i) proc.processBlock (buf, midi);
    if (auto* sme = dynamic_cast<SuperMatrixEditor*> (ed.get()))
        sme->showReadout ("VCF FREQUENCY", proc.apvts.getParameter ("cutoff")->getCurrentValueAsText());
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, os);
    std::printf ("snapshot written: %s\n", out.getFullPathName().toRawUTF8());
}

// --probe file...: import real dumps, play every patch, list silent ones.
static void probe (int argc, char** argv)
{
    for (int a = 2; a < argc; ++a)
    {
        SuperMatrixProcessor proc;
        proc.prepareToPlay (48000.0, 256);
        const auto msg = proc.importFile (juce::File (juce::String (argv[a])));
        std::printf ("%s\n  %s\n", argv[a], msg.toRawUTF8());
        int silent = 0;
        for (int bi = 0; bi < proc.numBanks(); ++bi)
        {
            if (proc.bank (bi).kind != "IMPORT") continue;
            const auto patches = proc.bank (bi).patches;
            for (size_t i = 0; i < patches.size(); ++i)
            {
                auto st = renderPatch (proc, patches[i], { 48, 60, 64, 67 }, 2.0, 1.2);
                const bool bad = ! st.finite || st.peak < 0.003f;
                if (bad) ++silent;
                std::printf ("  %c %02d %-9s peak %.4f rms %.5f%s\n", bad ? '!' : ' ', (int) i, patches[i].name.toRawUTF8(),
                             st.peak, st.rms, st.finite ? "" : " NaN");
            }
        }
        std::printf ("  silent: %d\n", silent);
    }
}

int main (int argc, char** argv)
{
    if (argc >= 3 && juce::String (argv[1]) == "--probe")
    {
        juce::ScopedJuceInitialiser_GUI gui;
        probe (argc, argv);
        return 0;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--snapshot")
    {
        snapshot (juce::File (juce::String (argv[2])));
        return 0;
    }

    juce::ScopedJuceInitialiser_GUI gui;
    testParams();
    testXpander();
    testMatrix();
    testFiles();
    testFactory();
    testFilterModesAndKeyModes();
    testCpu();
    testRefSys();
    testNoteDetail();
    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
