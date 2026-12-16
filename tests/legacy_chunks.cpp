// Arguments: old native library (1.1.1), new native library (1.2.0), 20 factory XPL chunks in order.
#include "mpc_vst2_abi.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <vector>

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    return op == audioMasterVersion ? 2400 : 0;
}

static AEffect* openPlugin(const char* path)
{
    void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        std::fprintf(stderr, "dlopen(%s): %s\n", path, dlerror());
        return nullptr;
    }
    auto entry = reinterpret_cast<AEffect* (*)(audioMasterCallback)>(dlsym(lib, "VSTPluginMain"));
    return entry ? entry(host) : nullptr;
}

static std::vector<unsigned char> getChunk(AEffect* fx)
{
    void* ptr = nullptr;
    auto n = fx->dispatcher(fx, effGetChunk, 0, 0, &ptr, 0);
    if (n <= 0 || !ptr) return {};
    auto* bytes = static_cast<const unsigned char*>(ptr);
    return {bytes, bytes + n};
}

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    auto* old = openPlugin(argv[1]);
    auto* now = openPlugin(argv[2]);
    if (!old || !now || old->uniqueID != now->uniqueID || old->numPrograms != argc - 3 ||
        old->numParams != 19 || now->numParams != 19) {
        std::fprintf(stderr, "Unexpected plugin metadata\n");
        return 2;
    }

    int errors = 0;
    for (int i = 0; i < old->numPrograms; ++i) {
        old->dispatcher(old, effSetProgram, 0, i, nullptr, 0);
        std::ifstream stream(argv[i + 3], std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(stream)), {});
        if (bytes.empty()) return 2;

        auto compare = [&](const char* phase) {
            for (int k = 0; k < 19; ++k) {
                float a = old->getParameter(old, k);
                float b = now->getParameter(now, k);
                if (!(std::fabs(a - b) < 1e-5f)) {
                    std::printf("MISMATCH %s program %d param %d: old=%g new=%g\n", phase, i, k, a, b);
                    ++errors;
                }
            }
        };

        // 1. Factory XPL chunk matches old built-in program
        now->dispatcher(now, effSetChunk, 0, static_cast<VstIntPtr>(bytes.size()), bytes.data(), 0);
        compare("XPL");

        // 2. Old chunk with edited Level restored into new build (MPC 3.11 selects stored program first)
        old->setParameter(old, 0, 0.314f);
        auto oldChunk = getChunk(old);
        if (oldChunk.empty()) return 2;
        now->dispatcher(now, effSetProgram, 0, i, nullptr, 0);
        now->dispatcher(now, effSetChunk, 0, static_cast<VstIntPtr>(oldChunk.size()), oldChunk.data(), 0);
        compare("edited project chunk");

        // Compare full serialized chunks byte-for-byte
        auto nowChunk = getChunk(now);
        if (nowChunk != oldChunk) {
            std::printf("CHUNK DIFF program %d: old=%zu bytes, new=%zu bytes\n", i, oldChunk.size(), nowChunk.size());
            ++errors;
        }

        // 3. Follow-up effSetProgram from older Sounds browsers preserves restored state
        now->dispatcher(now, effSetProgram, 0, i, nullptr, 0);
        compare("follow-up program selection");
    }

    std::printf("PASS: %d programs, %d mismatches (XPL + full chunk + post-chunk guard)\n", old->numPrograms, errors);
    for (auto* fx : {old, now})
        fx->dispatcher(fx, effClose, 0, 0, nullptr, 0);
    return errors ? 1 : 0;
}
