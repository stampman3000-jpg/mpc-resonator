#include "Engine.h"
#include "Presets.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace resonator;

namespace {

constexpr int rate = 48000;
constexpr double tau = 6.283185307179586;

struct Audio {
    explicit Audio(double seconds) : left(static_cast<std::size_t>(rate * seconds)), right(left.size()) {}
    std::vector<float> left, right;
};

void littleEndian(std::ofstream& file, std::uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) {
        file.put(static_cast<char>(value & 0xff));
        value >>= 8;
    }
}

void writeWav(const std::filesystem::path& path, const Audio& audio)
{
    std::ofstream file(path, std::ios::binary);
    const auto bytes = static_cast<std::uint32_t>(audio.left.size() * 6);
    file.write("RIFF", 4);
    littleEndian(file, bytes + 36, 4);
    file.write("WAVEfmt ", 8);
    littleEndian(file, 16, 4);
    littleEndian(file, 1, 2);
    littleEndian(file, 2, 2);
    littleEndian(file, rate, 4);
    littleEndian(file, rate * 6, 4);
    littleEndian(file, 6, 2);
    littleEndian(file, 24, 2);
    file.write("data", 4);
    littleEndian(file, bytes, 4);

    double energy = 0;
    float peak = 0;
    for (std::size_t i = 0; i < audio.left.size(); ++i) {
        for (float sample : {audio.left[i], audio.right[i]}) {
            if (!std::isfinite(sample))
                throw std::runtime_error("Nonfinite audio in " + path.string());
            energy += sample * sample;
            peak = std::max(peak, std::fabs(sample));
            const auto value = static_cast<std::int32_t>(std::lround(std::clamp(sample, -1.0f, 1.0f) * 8388607.0f));
            littleEndian(file, static_cast<std::uint32_t>(value), 3);
        }
    }
    file.close();
    if (!file)
        throw std::runtime_error("Could not write " + path.string());
    std::printf("%-27s  %4.1f s  peak %6.1f dBFS  RMS %6.1f dBFS\n",
                path.filename().c_str(), static_cast<double>(audio.left.size()) / rate,
                20.0 * std::log10(peak), 10.0 * std::log10(energy / (2.0 * audio.left.size())));
}

struct Event {
    double seconds;
    int note;
    int velocity;
};

void play(Engine& engine, Audio& audio, const std::vector<Event>& phrase)
{
    int cursor = 0;
    for (const Event& event : phrase) {
        const int sample = static_cast<int>(std::lround(rate * event.seconds));
        engine.render(audio.left.data() + cursor, audio.right.data() + cursor, sample - cursor);
        engine.noteOn(0, event.note, event.velocity);
        cursor = sample;
    }
    engine.render(audio.left.data() + cursor, audio.right.data() + cursor,
                  static_cast<int>(audio.left.size()) - cursor);
}

Audio instrument(const Preset& preset)
{
    Engine engine;
    engine.setParameters(preset.values);
    engine.prepare(rate);
    const int root = preset.auditionNote;
    if (preset.values[Exciter] == Bow) {
        const double ring = .001 * preset.values[Decay] * (.62 + .0076 * preset.values[Material]);
        Audio audio(std::max(7.0, 3.6 + ring));
        play(engine, audio, {{.08, root, 104}, {.52, root + 7, 88}, {1.00, root + 14, 82},
                             {2.82, root + 14, 0}, {3.06, root + 7, 0}, {3.28, root, 0}});
        return audio;
    }

    if (preset.values[Decay] < 480) {
        Audio audio(3.25);
        play(engine, audio, {{.075, root, 108}, {.19, root, 0}, {.40, root, 57}, {.51, root, 0},
                             {.735, root + 7, 115}, {.82, root + 7, 0}, {.91, root + 12, 84},
                             {1.02, root + 12, 0}, {1.105, root, 124}, {1.24, root, 0},
                             {1.40, root + 3, 96}, {1.53, root + 3, 0}});
        return audio;
    }

    Audio audio(5.8);
    play(engine, audio, {{.075, root, 76}, {.30, root, 0}, {.65, root + 7, 107}, {.90, root + 7, 0},
                         {1.10, root + 12, 120}, {1.32, root + 12, 0}, {1.51, root + 4, 85},
                         {1.60, root + 7, 81}, {1.70, root, 101}, {2.0, root, 0},
                         {2.0, root + 4, 0}, {2.0, root + 7, 0}});
    return audio;
}

Audio insert(const Preset& preset)
{
    Engine engine(true);
    engine.setParameters(preset.values);
    engine.prepare(rate);
    Audio source(5.8), output(5.8);
    std::uint32_t noise = 43;
    for (int hit = 0; hit < 8; ++hit) {
        const int offset = static_cast<int>((.075 + .32 * hit) * rate);
        const float amplitude = hit % 3 == 0 ? .85f : .58f;
        const bool low = hit % 3 == 0;
        for (int i = 0; i < rate / 5; ++i) {
            const double seconds = static_cast<double>(i) / rate;
            noise = 1664525U * noise + 1013904223U;
            const float white = static_cast<float>(noise >> 8) * (1.0f / 8388608.0f) - 1.0f;
            const double frequency = low ? 65.0 : 175.0;
            const double body = std::sin(tau * frequency * seconds + 2.0 * (1.0 - std::exp(-80.0 * seconds)));
            const float sample = amplitude * static_cast<float>(.70 * body * std::exp(-seconds * (low ? 38.0 : 95.0))
                                                                + .31 * white * std::exp(-80.0 * seconds));
            source.left[offset + i] = sample * (hit % 2 == 0 ? 1.0f : .59f);
            source.right[offset + i] = sample * (hit % 2 != 0 ? 1.0f : .59f);
        }
    }
    const int change = static_cast<int>(rate * 1.32);
    engine.render(output.left.data(), output.right.data(), change, source.left.data(), source.right.data());
    engine.noteOn(0, preset.auditionNote + 7, 100);
    engine.render(output.left.data() + change, output.right.data() + change,
                  static_cast<int>(output.left.size()) - change, source.left.data() + change, source.right.data() + change);
    return output;
}

std::string fileName(const char* name)
{
    std::string slug = name;
    for (char& character : slug) {
        if (character == ' ')
            character = '-';
        else if (character >= 'A' && character <= 'Z')
            character += 'a' - 'A';
    }
    return slug + ".wav";
}

void compareHeads(const std::filesystem::path& directory)
{
    std::filesystem::create_directories(directory);
    auto params = patch("Head study", 48, Membrane, Mallet,
                        {{Decay, 510}, {Position, 9}, {Material, 61}, {Damping, 29}, {Inharmonicity, 31},
                         {Hardness, 79}, {Stiffness, 95}, {Tone, 98}, {FmAmount, 0}, {Drive, 0}, {Level, 65}}).values;
    Engine engine;
    for (std::size_t head = 0; head < headNames.size(); ++head) {
        params[Head] = static_cast<float>(head);
        engine.setParameters(params);
        engine.prepare(rate);
        Audio audio(3.0);
        play(engine, audio, {{.075, 48, 116}, {.35, 48, 0}, {.70, 48, 68}, {.92, 48, 0},
                             {1.19, 55, 103}, {1.42, 55, 0}, {1.70, 62, 122}, {1.94, 62, 0}});
        writeWav(directory / fileName(headNames[head]), audio);
    }
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: render_presets output-directory\n");
        return 1;
    }
    const std::filesystem::path directory = argv[1];
    std::filesystem::create_directories(directory);
    for (const auto& preset : instrumentPresets)
        writeWav(directory / fileName(preset.name), instrument(preset));
    for (const auto& preset : insertPresets)
        writeWav(directory / ("fx-" + fileName(preset.name)), insert(preset));
    compareHeads(directory / "heads");
}
