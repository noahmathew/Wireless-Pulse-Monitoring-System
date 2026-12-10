# Setting default optimization and debug flags, enabling C++17 and compiler warnings.
CXXFLAGS ?= -O2 -g -std=c++17 -Wall -Wextra -Wpedantic
# Reading GTK compilation flags.
GTK_CFLAGS = $(shell pkg-config --cflags gtk+-3.0)
# Reading GTK linker flags.
GTK_LIBS = $(shell pkg-config --libs gtk+-3.0)

# Listing the application object files.
OBJECTS := bin/main.o bin/server.o bin/GUI.o bin/processor.o
# Tracking generated header dependencies.
DEPS := $(OBJECTS:.o=.d)
# Destination for workflow
TARGET := bin/pulse_monitor
# Cleaning the binary folder
CLEAN_BIN := rm -rf bin

all: $(TARGET)

# Dependency files required from GTK
check-deps:
	@pkg-config --exists gtk+-3.0 || { echo "GTK 3 development files required (libgtk-3-dev and pkg-config on Raspberry Pi OS)."; exit 1; }

$(OBJECTS): | check-deps

# Linking the final executable directly into the binary folder
$(TARGET): $(OBJECTS)
	mkdir -p bin
	g++ $(LDFLAGS) -o $@ $^ $(GTK_LIBS) $(LDLIBS) 

# Create objects
bin/%.o: %.cpp
	mkdir -p bin
	g++ $(CPPFLAGS) $(GTK_CFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

# Incorporating the generated dependency files for the header files.
-include $(DEPS)

clean:
	$(CLEAN_BIN)

# To make target names the file to produce
.PHONY: all check-deps clean

