CXX      ?= g++
TARGET   := hyprcube3d.so
SRCS     := src/main.cpp src/cube.cpp src/CubePassElement.cpp
HDRS     := src/globals.hpp src/cube.hpp src/CubePassElement.hpp

CXXFLAGS := -shared -fPIC --no-gnu-unique -O2 -std=c++2b -Wno-narrowing -Isrc

ifdef SYSROOT
  GLIB_CFLAGS := $(shell pkg-config --cflags glib-2.0 2>/dev/null || echo "-I/usr/include/glib-2.0 -I/usr/lib/$(shell uname -m)-linux-gnu/glib-2.0/include")
  HYPR_INC    := $(if $(wildcard $(SYSROOT)/usr/include/hyprland/src/Compositor.hpp),$(SYSROOT)/usr/include/hyprland,/usr/include/hyprland)
  INCLUDES    := -I$(HYPR_INC) \
                 -I$(HYPR_INC)/protocols \
                 -I$(HYPR_INC)/src \
                 -I$(SYSROOT)/usr/include \
                 -I$(SYSROOT)/usr/include/pixman-1 \
                 -I$(SYSROOT)/usr/include/libdrm \
                 -I$(SYSROOT)/usr/include/cairo \
                 -I$(SYSROOT)/usr/include/pango-1.0 \
                 $(GLIB_CFLAGS) \
                 -I/usr/include/harfbuzz \
                 -I/usr/include/freetype2
else
  INCLUDES    := $(shell pkg-config --cflags hyprland pixman-1 libdrm 2>/dev/null || pkg-config --cflags hyprland)
endif

.PHONY: all clean install

all: $(TARGET)

$(TARGET): $(SRCS) $(HDRS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET) $(INCLUDES)

clean:
	rm -f $(TARGET) $(TARGET).new

install: $(TARGET)
	install -Dm755 $(TARGET) "$(HOME)/.local/share/hyprland-plugins/$(TARGET)"
