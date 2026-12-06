#include "Engine.h"
#include "Presets.h"
#include "mpc_plugin.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

using namespace resonator;

#ifdef RESONATOR_INSERT
constexpr bool insert = true;
#else
constexpr bool insert = false;
#endif

static_assert(std::atomic<float>::is_always_lock_free);

bool used(const ParameterInfo& info) { return insert ? info.insert : info.instrument; }

mpc::PluginInfo pluginInfo()
{
    mpc::PluginInfo info;
    info.name = insert ? "Resonator FX" : "Resonator";
    info.vendor = "Stampman3000";
    info.uniqueId = insert ? MPC_FOURCC('R', 's', 'n', 'F') : MPC_FOURCC('R', 's', 'n', '1');
    info.version = 201;
    info.isInstrument = !insert;
    info.numInputs = insert ? 2 : 0;
    info.numOutputs = 2;
    info.wantsMidi = true;
    return info;
}

const Preset* presetBegin() { return insert ? std::begin(insertPresets) : std::begin(instrumentPresets); }
const Preset* presetEnd() { return insert ? std::end(insertPresets) : std::end(instrumentPresets); }

mpc::Param registerParam(std::size_t id, float initial)
{
    const auto& info = parameterInfo[id];
    switch (id) {
    case Body: return mpc::choiceParam(info.id, info.name, {"Bar", "Bell", "Plate", "Membrane", "Tube", "String"},
                                       static_cast<int>(initial));
    case Exciter: return mpc::choiceParam(info.id, info.name, {"Mallet", "Noise", "Pluck", "Bow"});
    case FmTarget: return mpc::choiceParam(info.id, info.name, {"Exciter", "Modes"}, static_cast<int>(initial));
    case Follow: return mpc::choiceParam(info.id, info.name, {"Fixed", "MIDI"}, static_cast<int>(initial));
    case Head: return mpc::choiceParam(info.id, info.name, {headNames.begin(), headNames.end()}, static_cast<int>(initial));
    default: break;
    }
    switch (info.kind) {
    case ParamKind::Log:
        return mpc::logParam(info.id, info.name, info.min, info.max, initial, info.unit, info.decimals);
    case ParamKind::Integer:
        return mpc::intParam(info.id, info.name, static_cast<int>(info.min), static_cast<int>(info.max),
                             static_cast<int>(initial), info.unit);
    default:
        return mpc::floatParam(info.id, info.name, info.min, info.max, initial, info.unit, info.decimals);
    }
}

class ResonatorPlugin final : public mpc::Plugin {
public:
    ResonatorPlugin() : mpc::Plugin(pluginInfo()), engine_(insert)
    {
        const auto& initial = presetBegin()->values;
        for (std::size_t id = 0; id < ParameterCount; ++id) {
            if (!used(parameterInfo[id]))
                continue;
            parameterIds_[addParam(registerParam(id, initial[id]))] = static_cast<Parameter>(id);
        }
        for (const Preset* preset = presetBegin(); preset != presetEnd(); ++preset) {
            std::vector<float> values;
            for (int i = 0; i < numParams(); ++i)
                values.push_back(preset->values[parameterIds_[i]]);
            addProgram(preset->name, std::move(values));
        }
        setProgram(0);
    }

    void prepare(double sampleRate, int) override
    {
        engine_.setParameters(snapshot());
        engine_.prepare(sampleRate);
    }

    void reset() override
    {
        engine_.setParameters(snapshot());
        engine_.reset();
    }

    void process(mpc::ProcessContext& context) override
    {
        engine_.setParameters(snapshot());
        int start = 0;
        for (int i = 0; i < context.numMidiEvents; ++i) {
            const auto& event = context.midi[i];
            const int offset = std::clamp(event.sampleOffset, start, context.numFrames);
            render(context, start, offset - start);
            start = offset;
            if (event.size != 3)
                continue;
            if (event.isNoteOn())
                engine_.noteOn(event.channel(), event.note(), event.velocity());
            else if (event.isNoteOff())
                engine_.noteOff(event.channel(), event.note());
            else if (event.isAllNotesOff())
                engine_.allNotesOff(event.channel(), event.controller() == 120);
        }
        render(context, start, context.numFrames - start);
    }

private:
    Parameters snapshot() const
    {
        auto values = defaultParameters();
        for (int i = 0; i < numParams(); ++i)
            values[parameterIds_[i]] = get(i);
        return values;
    }

    void render(const mpc::ProcessContext& context, int start, int frames)
    {
        if (frames == 0)
            return;
        float* left = context.outputs && context.outputs[0] ? context.outputs[0] + start : nullptr;
        float* right = context.outputs && context.outputs[1] ? context.outputs[1] + start : nullptr;
        const float* inLeft = insert && context.inputs && context.inputs[0] ? context.inputs[0] + start : nullptr;
        const float* inRight = insert && context.inputs && context.inputs[1] ? context.inputs[1] + start : nullptr;
        engine_.render(left, right, frames, inLeft, inRight);
    }

    std::array<Parameter, ParameterCount> parameterIds_ {};
    Engine engine_;
};

VstIntPtr dispatch(AEffect* effect, VstInt32 opcode, VstInt32 index, VstIntPtr size, void* data, float option)
{
    // SDK chunks store stable IDs. A 0.1 chunk has all parameters except the last one, Head.
    const auto* bytes = static_cast<const unsigned char*>(data);
    const bool legacy = opcode == effSetChunk && size >= 12 && bytes && std::memcmp(bytes, "MPCP", 4) == 0
                     && bytes[8] == effect->numParams - 1 && bytes[9] == 0 && bytes[10] == 0 && bytes[11] == 0;
    if (!legacy)
        return mpc::detail::dispatcher(effect, opcode, index, size, data, option);

    auto* plugin = static_cast<ResonatorPlugin*>(effect->object);
    const int head = effect->numParams - 1;
    const float previous = plugin->getNormalised(head);
    plugin->setNormalised(head, 0.0f);
    const auto loaded = mpc::detail::dispatcher(effect, opcode, index, size, data, option);
    if (loaded == 0)
        plugin->setNormalised(head, previous);
    return loaded;
}

} // namespace

extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)
{
    if (host && !host(nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f))
        return nullptr;
    AEffect* effect = mpc::detail::createEffect(new ResonatorPlugin(), host);
    if (effect)
        effect->dispatcher = &dispatch;
    return effect;
}

#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
#endif
