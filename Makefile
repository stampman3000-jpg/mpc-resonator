BUILD ?= build/native
OPT ?= -O3
CXXFLAGS += -std=c++17 $(OPT) -Wall -Wextra -Wpedantic -Werror -MMD -MP \
            -fPIC -fvisibility=hidden -fvisibility-inlines-hidden $(ARCH_FLAGS)
CPPFLAGS += -Idsp

ifeq ($(shell uname -s),Darwin)
LIB_SUFFIX ?= .dylib
SHARED := -dynamiclib
else
LIB_SUFFIX ?= .so
SHARED := -shared -Wl,--no-undefined -Wl,--gc-sections -Wl,--exclude-libs,ALL \
          -Wl,--version-script,$(MPC_SDK)/tools/exports.map -static-libstdc++ -static-libgcc
LDLIBS += -ldl
endif

SYNTH := $(BUILD)/resonator$(LIB_SUFFIX)
INSERT := $(BUILD)/resonator-fx$(LIB_SUFFIX)
ENGINE := $(BUILD)/dsp/Engine.o
FX_OBJECTS := $(addprefix $(BUILD)/plugin/ResonatorFX/src/,InsertEngine.o ResonatorFX.o)

.PHONY: test bench renders ui toybox painted-lid skin-params plugin test-abi test-plugin test-fx sdk-check
test: $(BUILD)/test_engine
	$(BUILD)/test_engine

bench: $(BUILD)/bench_engine
	$(BUILD)/bench_engine

renders: $(BUILD)/render_presets
	$(BUILD)/render_presets docs/renders

skin-params: plugin $(BUILD)/host_sim
	$(BUILD)/host_sim $(SYNTH) dump >$(BUILD)/instrument.json

ui: skin-params
	python3 tools/skins.py --sdk "$(MPC_SDK)" --instrument $(BUILD)/instrument.json

toybox painted-lid: skin-params
	python3 tools/toybox_skin.py --sdk "$(MPC_SDK)" --instrument $(BUILD)/instrument.json --skin $@

plugin: sdk-check $(SYNTH)

test-abi: plugin $(BUILD)/test_plugin
	$(BUILD)/test_plugin $(SYNTH) tests/fixtures

test-plugin: test-abi $(BUILD)/host_sim
	$(BUILD)/host_sim $(SYNTH) test --notes 48,55,60 --block 256 --playing

test-fx: $(INSERT) $(BUILD)/host_sim $(BUILD)/insert_levels
	$(BUILD)/host_sim $(INSERT) test --block 256 --playing
	$(BUILD)/insert_levels $(INSERT) $(if $(FX_LEGACY),"$(FX_LEGACY)")

sdk-check:
	@test -f "$(MPC_SDK)/framework/mpc_plugin.h" || { \
	  echo 'Set MPC_SDK to an Akai MPC Plugin Builder SDK checkout.' >&2; exit 1; }

$(BUILD)/plugin/Plugin.o: plugin/Plugin.cpp | sdk-check
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -isystem "$(MPC_SDK)/framework" -c $< -o $@

$(BUILD)/plugin/ResonatorFX/src/ResonatorFX.o: plugin/ResonatorFX/src/ResonatorFX.cpp | sdk-check
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -isystem "$(MPC_SDK)/framework" -c $< -o $@

$(SYNTH): $(ENGINE) $(BUILD)/plugin/Plugin.o
	$(CXX) $(ARCH_FLAGS) $(LDFLAGS) $(SHARED) $^ $(LDLIBS) -o $@

$(INSERT): $(FX_OBJECTS)
	$(CXX) $(ARCH_FLAGS) $(LDFLAGS) $(SHARED) $^ $(LDLIBS) -o $@

$(BUILD)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD)/test_engine: $(ENGINE) $(BUILD)/tests/test_engine.o
	$(CXX) $(ARCH_FLAGS) $(LDFLAGS) $^ -o $@

$(BUILD)/bench_engine: $(ENGINE) $(BUILD)/tests/bench_engine.o
	$(CXX) $(ARCH_FLAGS) $(LDFLAGS) $^ -o $@

$(BUILD)/render_presets: $(ENGINE) $(BUILD)/tools/render_presets.o
	$(CXX) $(ARCH_FLAGS) $(LDFLAGS) $^ -o $@

$(BUILD)/test_plugin: tests/test_plugin.cpp dsp/Parameters.h dsp/Presets.h | sdk-check
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -isystem "$(MPC_SDK)/framework" $(LDFLAGS) $< -ldl -o $@

$(BUILD)/insert_levels: tests/insert_levels.cpp | sdk-check
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -isystem "$(MPC_SDK)/framework" $(LDFLAGS) $< -ldl -o $@

$(BUILD)/host_sim: $(MPC_SDK)/tools/host-sim/host_sim.cpp | sdk-check
	@mkdir -p $(@D)
	$(CXX) -std=c++17 -O2 $(ARCH_FLAGS) $< -ldl -pthread -o $@

-include $(ENGINE:.o=.d)
-include $(BUILD)/plugin/Plugin.d
-include $(BUILD)/tests/test_engine.d $(BUILD)/tests/bench_engine.d $(BUILD)/tests/test_plugin.d
-include $(BUILD)/tools/render_presets.d
-include $(FX_OBJECTS:.o=.d) $(BUILD)/insert_levels.d
