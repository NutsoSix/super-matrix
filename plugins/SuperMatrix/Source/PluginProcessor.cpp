#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace smx;

SuperMatrixProcessor::SuperMatrixProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& d = paramDefs();
    for (int i = 0; i < pi::NumParams; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (d[(size_t) i].id);
        jassert (raw[(size_t) i] != nullptr);
        P[(size_t) i] = d[(size_t) i].def;
    }
    refOn = apvts.getRawParameterValue ("refon");      refRoom = apvts.getRawParameterValue ("refroom");
    refStage = apvts.getRawParameterValue ("refstage"); refWall = apvts.getRawParameterValue ("refwall");
    refMix = apvts.getRawParameterValue ("refmix");
    perNote = apvts.getRawParameterValue ("pernote");
   #if NOTEDETAIL_VST3
    vst3Extension = notedetail::createNoteExpressionExtension();
   #endif

    banks.push_back (factoryBank());
    Bank user;
    user.name = "USER";
    user.kind = "USER";
    user.patches.resize (100);
    for (int i = 0; i < 100; ++i)
        user.patches[(size_t) i].name = "USER " + juce::String (i).paddedLeft ('0', 2);
    banks.push_back (user);
}

SuperMatrixProcessor::~SuperMatrixProcessor()
{
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout SuperMatrixProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> out;

    for (const auto& d : paramDefs())
    {
        const juce::ParameterID id { d.id, 2 };
        switch (d.kind)
        {
            case Kind::Choice:
                out.push_back (std::make_unique<juce::AudioParameterChoice> (id, d.name, d.choices, (int) d.def));
                break;
            case Kind::Bool:
                out.push_back (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f));
                break;
            case Kind::Float:
            default:
            {
                const auto fmt = d.fmt;
                auto attrs = juce::AudioParameterFloatAttributes()
                                 .withStringFromValueFunction ([fmt] (float v, int) { return formatValue (fmt, v); });
                out.push_back (std::make_unique<juce::AudioParameterFloat> (id, d.name,
                                   juce::NormalisableRange<float> (d.lo, d.hi, 0.0f), d.def, attrs));
                break;
            }
        }
    }
    // REF SYS (0.3.0), after the patch table: patches, banks and SysEx leave these alone.
    auto pct = [] (const juce::String& id, const juce::String& name, float def, std::function<juce::String (float)> text)
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 2 }, name, juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), def,
                   juce::AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); }));
    };
    auto percent = [] (float v) { return juce::String (juce::roundToInt (v)) + " %"; };
    out.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "refon", 2 }, "Ref Sys", false));
    out.push_back (pct ("refroom", "Ref Sys Room", 30.0f, percent));
    out.push_back (pct ("refstage", "Ref Sys Stage", 50.0f, [] (float v) { return "x" + juce::String (0.85f + 0.5f * v / 100.0f, 2); }));
    out.push_back (pct ("refwall", "Ref Sys Wall Bass", 50.0f, [] (float v) { return "+" + juce::String (5.0f * v / 100.0f, 1) + " dB"; }));
    out.push_back (pct ("refmix", "Ref Sys Mix", 100.0f, percent));
    // PER-NOTE (0.4.0): not part of a patch either. Off = every session plays as before.
    out.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "pernote", 2 }, "Per-Note Expression", false));
    return { out.begin(), out.end() };
}

// REF SYS on the output, after the engine. Zero latency; MIX blends the dry output back in. No allocation:
// the dry copy goes through buffers sized in prepareToPlay, in chunks.
void SuperMatrixProcessor::processReferenceSystem (float* l, float* r, int n) noexcept
{
    if (refOn == nullptr || refOn->load (std::memory_order_relaxed) < 0.5f || refDryL.empty()) { refWasOn = false; return; }
    if (! refWasOn) { refSys.reset(); refWasOn = true; }
    const smx::ReferenceSystem::Params rp { refRoom->load (std::memory_order_relaxed) * 0.01f,
                                            refStage->load (std::memory_order_relaxed) * 0.01f,
                                            refWall->load (std::memory_order_relaxed) * 0.01f };
    const float wet = juce::jlimit (0.0f, 1.0f, refMix->load (std::memory_order_relaxed) * 0.01f);
    const int cap = (int) refDryL.size();
    for (int done = 0; done < n;)
    {
        const int m = juce::jmin (cap, n - done);
        float* L = l + done; float* R = r + done;
        if (wet < 1.0f) { std::copy (L, L + m, refDryL.data()); std::copy (R, R + m, refDryR.data()); }
        refSys.process (L, R, m, rp);
        if (wet < 1.0f)
            for (int i = 0; i < m; ++i)
            {
                L[i] = refDryL[(size_t) i] + wet * (L[i] - refDryL[(size_t) i]);
                R[i] = refDryR[(size_t) i] + wet * (R[i] - refDryR[(size_t) i]);
            }
        done += m;
    }
}

void SuperMatrixProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    refSys.prepare (sampleRate);
    refDryL.assign ((size_t) juce::jmax (64, samplesPerBlock), 0.0f);
    refDryR.assign (refDryL.size(), 0.0f);
    refWasOn = false;
    keyboardState.reset();
    detail.reset();
    member.fill ({});
}

bool SuperMatrixProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SuperMatrixProcessor::releaseSustained (const float* p)
{
    for (int n = 0; n < 128; ++n)
    {
        for (int ch = 0; ch <= 16; ++ch)
            if ((sustainedNotes[(size_t) n] >> ch) & 1u) engine.noteOff (n, 0.0f, p, ch);
        sustainedNotes[(size_t) n] = 0;
    }
}

// VST3 note expression: one note, found by the host's id.
void SuperMatrixProcessor::handleExpression (const notedetail::Expression& e)
{
    if (e.id < 0) return;
    perNoteSeen.store (true, std::memory_order_relaxed);
    if (perNote->load (std::memory_order_relaxed) < 0.5f) return;
    engine.forNotes ([&] (int, const PerNote& n) { return n.id == e.id; }, [&] (PerNote& n)
    {
        if      (e.type == notedetail::exprTuning)   n.expression = notedetail::unitToSemis (e.value);
        else if (e.type == notedetail::exprPressure) n.pressure = (float) e.value;
        else if (e.type == notedetail::exprTimbre)   n.timbre = (float) e.value;
    });
}

// With PER-NOTE on: polyphonic aftertouch plays its own note, and channels 2..16 are MPE member
// channels, one note each. Channel 1 stays the master channel (the whole synth).
bool SuperMatrixProcessor::handleMember (const juce::MidiMessage& m)
{
    const int ch = m.getChannel();
    if (m.isAftertouch() || (ch > 1 && (m.isPitchWheel() || m.isChannelPressure())))
        perNoteSeen.store (true, std::memory_order_relaxed);
    if (perNote->load (std::memory_order_relaxed) < 0.5f) return false;

    if (m.isAftertouch())
    {
        const float v = (float) m.getAfterTouchValue() / 127.0f;
        const int key = m.getNoteNumber();
        engine.forNotes ([&] (int n, const PerNote& pn) { return n == key && pn.onChannel (ch); }, [&] (PerNote& pn) { pn.pressure = v; });
        return true;
    }
    if (ch < 2) return false;

    auto& c = member[(size_t) ch];
    auto mine = [ch] (int, const PerNote& pn) { return pn.channel == ch; };
    if (m.isPitchWheel())
    {
        c.bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
        engine.forNotes (mine, [&] (PerNote& pn) { pn.bend = c.bend * memberBendRange; });
        return true;
    }
    if (m.isChannelPressure())
    {
        c.pressure = (float) m.getChannelPressureValue() / 127.0f;
        engine.forNotes (mine, [&] (PerNote& pn) { pn.pressure = c.pressure; });
        return true;
    }
    if (m.isController())
    {
        const int v = m.getControllerValue();
        switch (m.getControllerNumber())
        {
            case 74:
                c.timbre = (float) v / 127.0f;
                engine.forNotes (mine, [&] (PerNote& pn) { pn.timbre = c.timbre; });
                return true;
            case 101: c.rpnMsb = v; return true;
            case 100: c.rpnLsb = v; return true;
            case 6:   // RPN 0: bend range of all member channels
                if (c.rpnMsb == 0 && c.rpnLsb == 0) memberBendRange = (float) juce::jlimit (0, 96, v);
                return true;
            default: break;
        }
    }
    return false;
}

void SuperMatrixProcessor::handleMidi (const juce::MidiMessage& m)
{
    auto& G = engine.globals;
    const float* p = P.data();

    if (m.isNoteOn())
    {
        const auto d = detail.take (m);
        if (d.fine) fineVelocitySeen.store (true, std::memory_order_relaxed);
        PerNote pn;
        if (perNote->load (std::memory_order_relaxed) > 0.5f)
        {
            const int ch = m.getChannel();
            pn.id = d.id;
            pn.tuning = d.tuning;
            pn.channel = ch;
            if (ch > 1)
            {
                const auto& c = member[(size_t) ch];
                pn.bend = c.bend * memberBendRange; pn.pressure = c.pressure; pn.timbre = c.timbre;
            }
            sustainedNotes[(size_t) m.getNoteNumber()] &= ~((1u << ch) | 1u);
        }
        else
            sustainedNotes[(size_t) m.getNoteNumber()] = 0;
        engine.noteOn (m.getNoteNumber(), d.velocity, p, pn);
        midiActivity.store (6);
    }
    else if (m.isNoteOff())
    {
        const int n = m.getNoteNumber();
        const int ch = perNote->load (std::memory_order_relaxed) > 0.5f ? m.getChannel() : 0;
        if (sustainDown) sustainedNotes[(size_t) n] |= 1u << ch;
        else             engine.noteOff (n, m.getFloatVelocity(), p, ch);
    }
    else if (m.isAllSoundOff())
    {
        engine.allSoundOff();
        sustainedNotes.fill (0);
    }
    else if (m.isAllNotesOff())
    {
        engine.allNotesOff (p);
        sustainedNotes.fill (0);
    }
    else if (handleMember (m)) return;
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        const float v = (float) m.getControllerValue() / 127.0f;
        switch (cc)
        {
            case 1:  G.wheel = v; break;
            case 2:  G.lever3 = v; break;
            case 4:  G.ped1 = v; break;
            case 11: G.ped2 = v; break;
            case 64:
            {
                const bool down = v >= 0.5f;
                if (sustainDown && ! down) releaseSustained (p);
                sustainDown = down;
                break;
            }
            case 88: detail.velocityPrefix (m.getChannel(), m.getControllerValue()); break;
            default: break;
        }
    }
    else if (m.isPitchWheel())       G.bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isChannelPressure())  channelPressure = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())       polyPressure[(size_t) m.getNoteNumber()] = (float) m.getAfterTouchValue() / 127.0f;
    else if (m.isProgramChange())
    {
        pendingProgram.store (m.getProgramChangeNumber());
        triggerAsyncUpdate();
    }

    if (m.isChannelPressure() || m.isAftertouch())
    {
        float pp = channelPressure;
        for (auto x : polyPressure) pp = juce::jmax (pp, x);
        G.pressure = pp;
    }
}

void SuperMatrixProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (numSamples <= 0) return;

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    for (int i = 0; i < pi::NumParams; ++i)
        P[(size_t) i] = raw[(size_t) i]->load (std::memory_order_relaxed);

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    juce::HeapBlock<float> monoScratch;
    if (right == nullptr)
    {
        monoScratch.calloc ((size_t) numSamples);
        right = monoScratch.get();
    }

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, numSamples, meta.samplePosition);
        if (t > pos)
        {
            engine.render (left + pos, right + pos, t - pos, P.data());
            pos = t;
        }
        juce::Optional<notedetail::Expression> expr;
        if (detail.read (meta.data, meta.numBytes, expr))
        {
            if (expr.hasValue()) handleExpression (*expr);
            continue;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        engine.render (left + pos, right + pos, numSamples - pos, P.data());

    processReferenceSystem (left, right, numSamples);

    if (buffer.getNumChannels() == 1)
        for (int i = 0; i < numSamples; ++i) left[i] = 0.5f * (left[i] + right[i]);
}

// ===========================================================================
//  Librarian
// ===========================================================================
Patch SuperMatrixProcessor::capturePatch() const
{
    Patch p;
    p.name = patchName;
    p.origin = patchOrigin;
    for (int i = 0; i < pi::NumParams; ++i)
        p[i] = raw[(size_t) i]->load();
    return p;
}

void SuperMatrixProcessor::applyPatch (const Patch& p)
{
    const auto& d = paramDefs();
    for (int i = 0; i < pi::NumParams; ++i)
        if (auto* prm = apvts.getParameter (d[(size_t) i].id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (d[(size_t) i].lo, d[(size_t) i].hi, p[i])));

    patchName = p.name;
    patchOrigin = p.origin;
    edited = false;
    sendChangeMessage();
}

void SuperMatrixProcessor::selectPatch (int bankIndex, int patchIndex)
{
    if (banks.empty()) return;
    currentBank = juce::jlimit (0, (int) banks.size() - 1, bankIndex);
    const auto& b = banks[(size_t) currentBank];
    if (b.patches.empty()) return;
    currentPatch = juce::jlimit (0, (int) b.patches.size() - 1, patchIndex);
    applyPatch (b.patches[(size_t) currentPatch]);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void SuperMatrixProcessor::stepPatch (int delta)
{
    const auto& b = banks[(size_t) currentBank];
    const int n = (int) b.patches.size();
    if (n > 0) selectPatch (currentBank, (currentPatch + delta + n) % n);
}

void SuperMatrixProcessor::stepBank (int delta)
{
    const int n = (int) banks.size();
    const int nb = (currentBank + delta + n) % n;
    selectPatch (nb, juce::jmin (currentPatch, (int) banks[(size_t) nb].patches.size() - 1));
}

void SuperMatrixProcessor::initPatch()
{
    Patch p;
    p.name = "INIT";
    applyPatch (p);
}

int SuperMatrixProcessor::writableBankFor (int bankIndex)
{
    if (banks[(size_t) bankIndex].kind != "FACTORY")
        return bankIndex;
    for (int i = 0; i < (int) banks.size(); ++i)
        if (banks[(size_t) i].kind == "USER") return i;
    return bankIndex;
}

void SuperMatrixProcessor::storePatch (int patchIndex, const juce::String& newName)
{
    const int bi = writableBankFor (currentBank);
    auto& b = banks[(size_t) bi];
    patchIndex = juce::jlimit (0, 99, patchIndex);
    while ((int) b.patches.size() <= patchIndex) b.patches.push_back (Patch());

    auto p = capturePatch();
    if (newName.isNotEmpty()) p.name = newName.toUpperCase().substring (0, 16);
    b.patches[(size_t) patchIndex] = p;
    currentBank = bi;
    currentPatch = patchIndex;
    patchName = p.name;
    edited = false;
    sendChangeMessage();
}

void SuperMatrixProcessor::renameCurrent (const juce::String& newName)
{
    patchName = newName.toUpperCase().substring (0, 16);
    edited = true;
    sendChangeMessage();
}

juce::String SuperMatrixProcessor::importFile (const juce::File& f)
{
    const auto ext = f.getFileExtension().toLowerCase();

    if (ext == ".smxbank" || ext == ".xml")
    {
        auto xml = juce::XmlDocument::parse (f);
        if (xml == nullptr || ! xml->hasTagName ("BANK")) return "Not a Super Matrix bank file.";
        auto b = bankFromXml (*xml);
        b.kind = "IMPORT";
        const int count = (int) b.patches.size();
        banks.push_back (b);
        selectPatch ((int) banks.size() - 1, 0);
        return "Loaded " + juce::String (count) + " patches from " + f.getFileName();
    }

    auto r = sysex::importFile (f);
    if (r.patches.empty()) return r.error;

    // Banks of 100, in the order of the dump.
    const auto base = f.getFileNameWithoutExtension().toUpperCase().substring (0, 18);
    const int total = (int) r.patches.size();
    const int firstNew = (int) banks.size();
    for (int start = 0; start < total; start += 100)
    {
        Bank b;
        b.kind = "IMPORT";
        b.name = total > 100 ? base + " " + juce::String (start / 100 + 1) : base;
        for (int i = start; i < juce::jmin (total, start + 100); ++i)
            b.patches.push_back (r.patches[(size_t) i]);
        banks.push_back (b);
    }

    selectPatch (firstNew, 0);

    juce::String s = "Loaded " + juce::String (total) + (total == 1 ? " patch: " : " patches: ");
    if (r.matrix > 0)  s << r.matrix << " Matrix-6/1000";
    if (r.matrix > 0 && r.xpander > 0) s << ", ";
    if (r.xpander > 0) s << r.xpander << " Matrix-12/Xpander";
    if (r.badChecksum > 0) s << " (" << r.badChecksum << " bad checksums)";
    return s;
}

bool SuperMatrixProcessor::saveBank (int bankIndex, const juce::File& f)
{
    if (bankIndex < 0 || bankIndex >= (int) banks.size()) return false;
    auto x = bankToXml (banks[(size_t) bankIndex]);
    return x->writeTo (f);
}

void SuperMatrixProcessor::deleteBank (int bankIndex)
{
    if (bankIndex < 0 || bankIndex >= (int) banks.size()) return;
    if (banks[(size_t) bankIndex].kind != "IMPORT") return;   // factory and user banks stay
    banks.erase (banks.begin() + bankIndex);
    if (currentBank >= bankIndex) currentBank = juce::jmax (0, currentBank - 1);
    currentPatch = 0;
    sendChangeMessage();
}

// Fixed at 100 (one Matrix bank). Hosts read the program count once, when the
// plugin loads (the VST3 "Program" parameter's step count): a count that
// followed the current bank left them clamping every patch past the factory
// bank's last one back to it. Slots a bank does not fill are ignored.
int SuperMatrixProcessor::getNumPrograms()
{
    return kProgramsPerBank;
}

void SuperMatrixProcessor::setCurrentProgram (int index)
{
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm != nullptr && mm->isThisTheMessageThread())
    {
        if (index >= 0 && index < (int) banks[(size_t) currentBank].patches.size() && index != currentPatch)
            selectPatch (currentBank, index);
    }
    else
    {
        pendingProgram.store (index);
        triggerAsyncUpdate();
    }
}

const juce::String SuperMatrixProcessor::getProgramName (int index)
{
    const auto& b = banks[(size_t) currentBank];
    if (index >= 0 && index < (int) b.patches.size())
        return juce::String (index).paddedLeft ('0', 2) + " " + b.patches[(size_t) index].name;
    return juce::String (index).paddedLeft ('0', 2) + " --";
}

void SuperMatrixProcessor::handleAsyncUpdate()
{
    const int p = pendingProgram.exchange (-1);
    if (p >= 0 && p < (int) banks[(size_t) currentBank].patches.size()) selectPatch (currentBank, p);
}

// ===========================================================================
//  State
// ===========================================================================
void SuperMatrixProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement root ("SUPERMATRIX");
    root.setAttribute ("version", "0.4.0");
    root.setAttribute ("bank", currentBank);
    root.setAttribute ("patch", currentPatch);
    root.setAttribute ("name", patchName);
    root.setAttribute ("origin", patchOrigin);
    root.setAttribute ("edited", edited);

    if (auto params = apvts.copyState().createXml())
        root.addChildElement (params.release());

    auto* lib = root.createNewChildElement ("LIBRARY");
    for (const auto& b : banks)
        if (b.kind != "FACTORY")
            lib->addChildElement (bankToXml (b).release());

    copyXmlToBinary (root, destData);
}

void SuperMatrixProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;

    if (xml->hasTagName ("SUPERMATRIX"))
    {
        if (auto* lib = xml->getChildByName ("LIBRARY"))
        {
            banks.clear();
            banks.push_back (factoryBank());
            for (auto* b : lib->getChildWithTagNameIterator ("BANK"))
                banks.push_back (bankFromXml (*b));
        }
        if (auto* params = xml->getChildByName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*params));

        currentBank = juce::jlimit (0, (int) banks.size() - 1, xml->getIntAttribute ("bank", 0));
        currentPatch = juce::jmax (0, xml->getIntAttribute ("patch", 0));
        patchName = xml->getStringAttribute ("name", "INIT");
        patchOrigin = xml->getStringAttribute ("origin", "SUPER");
        edited = xml->getBoolAttribute ("edited", false);
    }
    else if (xml->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xml));   // bare parameter state
    }
    sendChangeMessage();
}

juce::AudioProcessorEditor* SuperMatrixProcessor::createEditor()
{
    return new SuperMatrixEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SuperMatrixProcessor();
}
