# Tests of the firmware logic on the PC (no board).
#   make        -> build and run
#   make FILTER=evolve  -> only the tests whose name contains "evolve"
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O1 -g -Wall -Wextra -Wno-unused-parameter \
            -fno-omit-frame-pointer
LDFLAGS  ?=
SRC_DIR  := ..
BUILD    := build
BIN      := $(BUILD)/pokeknomigochi_tests

SOURCES := main.cpp shim/shim.cpp test_pet.cpp test_dex.cpp test_i18n.cpp test_blit.cpp test_batcurve.cpp test_power.cpp test_battle.cpp test_wifi_text.cpp test_minigames.cpp test_dungeon.cpp test_buddy.cpp test_zones.cpp test_autorot.cpp test_press.cpp test_ota.cpp test_volley.cpp test_tower.cpp test_fishing.cpp test_pinball.cpp test_berrymatch.cpp test_picsnap.cpp test_picsnap_blur.cpp test_rushdefend.cpp test_tiltsnap.cpp test_gamertag.cpp test_wifi_known.cpp test_leaderboard.cpp test_cloud.cpp test_touch_filter.cpp \
           $(SRC_DIR)/src/pet.cpp $(SRC_DIR)/src/i18n.cpp $(SRC_DIR)/src/cloud.cpp

.PHONY: all run clean asan
all: run

$(BIN): $(SOURCES) framework.h shim/Arduino.h shim/Preferences.h $(wildcard $(SRC_DIR)/src/*.h) $(SRC_DIR)/host/dex_json.h
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -I shim -o $@ $(SOURCES) $(LDFLAGS)

run: $(BIN)
	@./$(BIN) $(FILTER)

# same suite under AddressSanitizer + UBSan: catches overflows and bad indices
asan: CXXFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
asan: BIN := $(BUILD)/pokeknomigochi_tests_asan
asan:
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -I shim -o $(BUILD)/pokeknomigochi_tests_asan $(SOURCES) $(LDFLAGS)
	@./$(BUILD)/pokeknomigochi_tests_asan $(FILTER)

clean:
	rm -rf $(BUILD)
