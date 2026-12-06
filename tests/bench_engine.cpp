#include "Engine.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace resonator;

namespace {

constexpr int blockSize = 256;
constexpr int trials = 5;

void measure(int rate, const char* scenario, bool insert, bool modulate)
{
    Engine engine(insert);
    auto params = defaultParameters();
    params[Body] = Plate;
    params[Exciter] = Bow;
    params[Hardness] = 75;
    params[Material] = 68;
    params[Decay] = 3100;
    params[FmAmount] = modulate ? 85.0f : 0.0f;
    params[FmTarget] = Modes;
    params[FmRatio] = 1.67f;
    params[Mix] = 70;
    engine.setParameters(params);
    engine.prepare(rate);
    const int blocks = rate / blockSize;
    std::array<float, blockSize> left {}, right {}, input {};
    for (int frame = 0; frame < blockSize; ++frame)
        input[frame] = .40f * std::sin(6.28318530718f * frame * 3 / blockSize);
    if (!insert) {
        for (int note : {39, 42, 45, 48, 51, 54, 57, 60})
            engine.noteOn(0, note, 110);
    }
    for (int block = 0; block < 24; ++block)
        engine.render(left.data(), right.data(), blockSize, input.data(), input.data());

    using Clock = std::chrono::steady_clock;
    std::array<double, trials> averages {};
    std::vector<double> timings;
    timings.reserve(trials * blocks);
    double checksum = 0.0;
    for (double& average : averages) {
        double elapsed = 0.0;
        for (int block = 0; block < blocks; ++block) {
            const auto before = Clock::now();
            engine.render(left.data(), right.data(), blockSize, input.data(), input.data());
            const auto now = Clock::now();
            const double microseconds = std::chrono::duration<double, std::micro>(now - before).count();
            elapsed += microseconds;
            timings.push_back(microseconds);
            checksum += std::fabs(left[block % blockSize]);
        }
        average = elapsed / blocks;
    }

    std::sort(averages.begin(), averages.end());
    std::sort(timings.begin(), timings.end());
    const double median = averages[trials / 2];
    const double p95 = timings[timings.size() * 95 / 100];
    const double budget = 1.0e6 * blockSize / rate;
    std::printf("%d Hz  %-19s  %8.2f us/block  %5.2f%% realtime  p95 %8.2f us  sum %.4f\n",
                rate, scenario, median, 100.0 * median / budget, p95, checksum);
}

} // namespace

int main()
{
    std::printf("Float modal engine | %d frames/block | median of %d one-second trials\n", blockSize, trials);
    for (int rate : {44100, 48000}) {
        measure(rate, "8 x 16 static", false, false);
        measure(rate, "8 x 16 mode FM", false, true);
        measure(rate, "Stereo insert FM", true, true);
    }
}
