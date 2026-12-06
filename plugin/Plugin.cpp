#include "Engine.h"
#include "Presets.h"
#include "mpc_plugin.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

using namespace resonator;

static_assert(std::atomic<float>::is_always_lock_free);

mpc::PluginInfo pluginInfo()
{
    mpc::PluginInfo info;
    info.name = "Resonator";
    info.vendor = "Stampman3000";
    info.uniqueId = MPC_FOURCC('R', 's', 'n', '1');
    info.version = 1000;
    info.isInstrument = true;
    info.numInputs = 0;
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
    case Exciter: return mpc::choiceParam(info.id, info.name, {"Mallet", "Noise", "Pluck", "Bow"});
    case FmTarget: return mpc::choiceParam(info.id, info.name, {"Exciter", "Modes"}, static_cast<int>(initial));
    case Head: return mpc::choiceParam(info.id, info.name, {headNames.begin(), headNames.end()}, static_cast<int>(initial));
    default: break;
    }
    if (info.kind == ParamKind::Log)
        return mpc::logParam(info.id, info.name, info.min, info.max, initial, info.unit, info.decimals);
    return mpc::floatParam(info.id, info.name, info.min, info.max, initial, info.unit, info.decimals);
}

class ResonatorPlugin final : public mpc::Plugin {
public:
    ResonatorPlugin() : mpc::Plugin(pluginInfo())
    {
        const auto& initial = instrumentPresets[0].values;
        for (std::size_t id = 0; id < ParameterCount; ++id)
            addParam(registerParam(id, initial[id]));
        for (const auto& preset : instrumentPresets)
            addProgram(preset.name, std::vector<float>(preset.values.begin(), preset.values.end()));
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
        Parameters values {};
        for (int i = 0; i < numParams(); ++i)
            values[i] = get(i);
        return values;
    }

    void render(const mpc::ProcessContext& context, int start, int frames)
    {
        if (frames == 0)
            return;
        float* left = context.outputs && context.outputs[0] ? context.outputs[0] + start : nullptr;
        float* right = context.outputs && context.outputs[1] ? context.outputs[1] + start : nullptr;
        engine_.render(left, right, frames);
    }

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
