#include "NoteExpression.h"
#include <pluginterfaces/vst/ivstnoteexpression.h>
#include <pluginterfaces/vst/ivstphysicalui.h>
#include <atomic>

namespace notedetail
{
using namespace Steinberg;
using namespace Steinberg::Vst;

namespace
{
// Holds no pointer to the plugin, so a host may keep it as long as it likes.
class Expressions final : public INoteExpressionController, public INoteExpressionPhysicalUIMapping
{
    static constexpr NoteExpressionTypeID kPressure = kCustomStart + 1;    // = kPressureExpression in Vst3NoteDetail.h
    struct Def { NoteExpressionTypeID id; const char* title; const char* brief; const char* unit; double def; int32 flags; };
    static const Def& def (int i)
    {
        static const Def d[] { { kTuningTypeID, "Tuning", "Tune", "st", 0.5, NoteExpressionTypeInfo::kIsBipolar },
                               { kPressure, "Pressure", "Press", "%", 0.0, NoteExpressionTypeInfo::kIsAbsolute },
                               { kBrightnessTypeID, "Timbre", "Timbre", "%", 0.5, NoteExpressionTypeInfo::kIsAbsolute } };
        return d[i];
    }
    static void copy (String128 out, const juce::String& s) { int i = 0; for (; i < 127 && i < s.length(); ++i) out[i] = (TChar) s[i]; out[i] = 0; }
    static bool known (NoteExpressionTypeID id) { return id == kTuningTypeID || id == kPressure || id == kBrightnessTypeID; }

public:
    virtual ~Expressions() = default;

    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    {
        if (FUnknownPrivate::iidEqual (iid, INLINE_UID_OF (INoteExpressionController)) || FUnknownPrivate::iidEqual (iid, INLINE_UID_OF (FUnknown)))
            *obj = static_cast<INoteExpressionController*> (this);
        else if (FUnknownPrivate::iidEqual (iid, INLINE_UID_OF (INoteExpressionPhysicalUIMapping)))
            *obj = static_cast<INoteExpressionPhysicalUIMapping*> (this);
        else { *obj = nullptr; return kNoInterface; }
        addRef();
        return kResultOk;
    }
    uint32 PLUGIN_API addRef() override  { return (uint32) ++refs; }
    uint32 PLUGIN_API release() override { const int r = --refs; if (r == 0) delete this; return (uint32) r; }

    int32 PLUGIN_API getNoteExpressionCount (int32 bus, int16) override { return bus == 0 ? 3 : 0; }

    tresult PLUGIN_API getNoteExpressionInfo (int32 bus, int16, int32 index, NoteExpressionTypeInfo& info) override
    {
        if (bus != 0 || index < 0 || index >= 3) return kResultFalse;
        const auto& d = def (index);
        info = {};
        info.typeId = d.id;
        copy (info.title, d.title); copy (info.shortTitle, d.brief); copy (info.units, d.unit);
        info.unitId = -1;
        info.valueDesc = { d.def, 0.0, 1.0, 0 };
        info.associatedParameterId = kNoParamId;
        info.flags = d.flags;
        return kResultOk;
    }

    tresult PLUGIN_API getNoteExpressionStringByValue (int32 bus, int16, NoteExpressionTypeID id, NoteExpressionValue v, String128 out) override
    {
        if (bus != 0 || ! known (id)) return kResultFalse;
        copy (out, id == kTuningTypeID ? juce::String (240.0 * (v - 0.5), 2) : juce::String (v * 100.0, 1));
        return kResultOk;
    }

    tresult PLUGIN_API getNoteExpressionValueByString (int32 bus, int16, NoteExpressionTypeID id, const TChar* s, NoteExpressionValue& v) override
    {
        if (bus != 0 || ! known (id) || s == nullptr) return kResultFalse;
        juce::String t;
        for (int i = 0; i < 127 && s[i] != 0; ++i) t << (juce::juce_wchar) s[i];
        const double x = t.getDoubleValue();
        v = juce::jlimit (0.0, 1.0, id == kTuningTypeID ? x / 240.0 + 0.5 : x / 100.0);
        return kResultOk;
    }

    tresult PLUGIN_API getPhysicalUIMapping (int32 bus, int16, PhysicalUIMapList& list) override
    {
        if (bus != 0) return kResultFalse;
        for (uint32 i = 0; i < list.count; ++i)
        {
            auto& m = list.map[i];
            m.noteExpressionTypeID = m.physicalUITypeID == kPUIXMovement ? (NoteExpressionTypeID) kTuningTypeID
                                   : m.physicalUITypeID == kPUIYMovement ? (NoteExpressionTypeID) kBrightnessTypeID
                                   : m.physicalUITypeID == kPUIPressure  ? kPressure : (NoteExpressionTypeID) kInvalidTypeID;
        }
        return kResultOk;
    }

private:
    std::atomic<int> refs { 1 };
};

struct Extension final : juce::VST3ClientExtensions
{
    Extension() : expressions (new Expressions()) {}
    ~Extension() override { expressions->release(); }
    int32_t queryIEditController (const TUID iid, void** obj) override
    {
        if (FUnknownPrivate::iidEqual (iid, INLINE_UID_OF (INoteExpressionController))
             || FUnknownPrivate::iidEqual (iid, INLINE_UID_OF (INoteExpressionPhysicalUIMapping)))
            return expressions->queryInterface (iid, obj);
        *obj = nullptr;
        return -1;
    }
    Expressions* expressions;
};
} // namespace

std::unique_ptr<juce::VST3ClientExtensions> createNoteExpressionExtension() { return std::make_unique<Extension>(); }
} // namespace notedetail
