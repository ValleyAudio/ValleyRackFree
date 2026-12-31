# Macro to use on any target where we don't normally want asserts
ASSERTOFF = -D NDEBUG

# Make _ASSERT=true will nullify our ASSERTOFF flag, thus allowing them
ifdef _ASSERT
ASSERTOFF =
endif

# This turns asserts off for make (plugin), not for test or perf
FLAGS += $(ASSERTOFF)

# FLAGS will be passed to both the C and C++ compiler
CFLAGS += -O3 -std=c99 -Isrc
CXXFLAGS += -O3 -Isrc -Idep/ValleyDSP/include
EXTRA_CXXFLAGS += -std=c++17

# Careful about linking to libraries, since you can't assume much about the user's environment and library search path.
# Static libraries are fine.
LDFLAGS +=

# Add .cpp and .c files to the build
SOURCES = $(wildcard src/*.cpp src/*.c src/*/*.cpp src/*/*.c src/*/*/*.cpp src/*/*/*.c)
SOURCES += $(wildcard dep/ValleyDSP/src/*.cpp dep/ValleyDSP/src/*/*.cpp dep/ValleyDSP/src/*/*/*.cpp)

# Must include the VCV plugin Makefile framework
RACK_DIR ?= $(HOME)/Dev/Rack-SDK

ROM_BINS := $(sort $(wildcard dep/ValleyDSP/rom/*.bin))
ROM_OBJECTS := $(patsubst dep/ValleyDSP/rom/%.bin, build/rom/%.cpp.o, $(ROM_BINS))
OBJECTS += $(ROM_OBJECTS)


# Convenience target for including files in the distributable release
#.PHONY: dist
#dist: all

DISTRIBUTABLES += $(wildcard LICENSE* *.pdf README*) res
include $(RACK_DIR)/plugin.mk

build/rom/%.cpp: dep/ValleyDSP/rom/%.bin dep/ValleyDSP/tools/gen_rom.py
	@mkdir -p $(@D)
	python3 dep/ValleyDSP/tools/gen_rom.py $< $@

build/rom/%.cpp.o: build/rom/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c -o $@ $<
