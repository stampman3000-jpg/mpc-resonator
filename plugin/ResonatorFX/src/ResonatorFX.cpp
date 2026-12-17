#include "InsertEngine.h"
#include "mpc_plugin.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace {

using namespace resonator::fx;
using resonator::headNames;
using resonator::ParamKind;

static_assert(std::atomic<float>::is_always_lock_free);

struct Preset {
    const char* name;
    Parameters values;
};

constexpr Preset patch(const char* name, int body,
                       std::initializer_list<std::pair<Parameter, float>> edits)
{
    auto values = defaultParameters();
    values[Body] = body;
    for (const auto& [parameter, value] : edits)
        values[parameter] = value;
    return {name, values};
}

constexpr Preset presets[] {
    patch("Tuned Bronze", resonator::Bell,
          {{Mix, 45}, {Root, 48}, {Decay, 1530}, {Material, 78}, {FmAmount, 12}}),
    patch("Pipe Doubler", resonator::Tube,
          {{Mix, 57}, {Root, 45}, {Follow, 1}, {Decay, 540}, {Inharmonicity, 72}, {Position, 37}, {FmAmount, 0}}),
    patch("Sheet Wash", resonator::Plate,
          {{Mix, 86}, {Root, 43}, {Decay, 3350}, {Material, 85}, {Position, 70}, {Damping, 47},
           {FmAmount, 72}, {FmRatio, .69f}, {Spread, 82}, {Drive, 30}}),
    patch("Drum Skin", resonator::Membrane,
          {{Head, resonator::TwinHead}, {Mix, 68}, {Root, 36}, {Decay, 375}, {Damping, 65},
           {Material, 24}, {Position, 18}, {FmAmount, 26}, {FmRatio, 1.6f}, {Drive, 47}}),
};

mpc::PluginInfo pluginInfo()
{
    mpc::PluginInfo info;
    info.name = "Resonator FX";
    info.vendor = "Stampman3000";
    info.uniqueId = MPC_FOURCC('R', 's', 'n', 'F');
    info.version = 1200;
    info.isInstrument = false;
    info.numInputs = 2;
    info.numOutputs = 2;
    info.wantsMidi = true;
    return info;
}

mpc::Param registerParam(std::size_t id, float initial)
{
    const auto& info = parameterInfo[id];
    switch (id) {
    case Body: return mpc::choiceParam(info.id, info.name, {"Bar", "Bell", "Plate", "Membrane", "Tube", "String"},
                                       static_cast<int>(initial));
    case Follow: return mpc::choiceParam(info.id, info.name, {"Fixed", "MIDI"}, static_cast<int>(initial));
    case Root: return mpc::intParam(info.id, info.name, static_cast<int>(info.min), static_cast<int>(info.max),
                                    static_cast<int>(initial));
    case Head: return mpc::choiceParam(info.id, info.name, {headNames.begin(), headNames.end()}, static_cast<int>(initial));
    default: break;
    }
    if (info.kind == ParamKind::Log)
        return mpc::logParam(info.id, info.name, info.min, info.max, initial, info.unit, info.decimals);
    return mpc::floatParam(info.id, info.name, info.min, info.max, initial, info.unit, info.decimals);
}

class ResonatorFX final : public mpc::Plugin {
public:
    ResonatorFX() : mpc::Plugin(pluginInfo())
    {
        for (std::size_t id = 0; id < ParameterCount; ++id)
            addParam(registerParam(id, presets[0].values[id]));
        for (const auto& preset : presets)
            addProgram(preset.name, {preset.values.begin(), preset.values.end()});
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
        engine_.reset(true);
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
        Parameters values {};
        for (std::size_t i = 0; i < values.size(); ++i)
            values[i] = get(static_cast<int>(i));
        return values;
    }

    void render(const mpc::ProcessContext& context, int start, int frames)
    {
        if (frames == 0)
            return;
        float* left = context.outputs && context.outputs[0] ? context.outputs[0] + start : nullptr;
        float* right = context.outputs && context.outputs[1] ? context.outputs[1] + start : nullptr;
        const float* inLeft = context.inputs && context.inputs[0] ? context.inputs[0] + start : nullptr;
        const float* inRight = context.inputs && context.inputs[1] ? context.inputs[1] + start : nullptr;
        engine_.render(left, right, frames, inLeft, inRight);
    }

    InsertEngine engine_;
};

VstIntPtr dispatch(AEffect* effect, VstInt32 opcode, VstInt32 index, VstIntPtr size, void* data, float option)
{
    // The 0.1 chunk contains all parameters except Head, which originally defaulted to Open.
    const auto* bytes = static_cast<const unsigned char*>(data);
    const bool legacy = opcode == effSetChunk && size >= 12 && bytes && std::memcmp(bytes, "MPCP", 4) == 0
                     && bytes[8] == Head && bytes[9] == 0 && bytes[10] == 0 && bytes[11] == 0;
    if (!legacy)
        return mpc::detail::dispatcher(effect, opcode, index, size, data, option);

    auto* plugin = mpc::detail::self(effect);
    const float previous = plugin->getNormalised(Head);
    plugin->setNormalised(Head, 0.0f);
    const auto loaded = mpc::detail::dispatcher(effect, opcode, index, size, data, option);
    if (!loaded)
        plugin->setNormalised(Head, previous);
    return loaded;
}

} // namespace

extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)
{
    if (host && !host(nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f))
        return nullptr;
    AEffect* effect = mpc::detail::createEffect(new ResonatorFX(), host);
    if (effect)
        effect->dispatcher = &dispatch;
    return effect;
}

#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
#endif
