CXX         ?= g++
TARGET      := hyprcube3d.so
STANDALONE  := hyprcube3d
SRCS        := src/main.cpp src/cube.cpp src/CubePassElement.cpp
HDRS        := src/globals.hpp src/compat.hpp src/cube.hpp src/CubePassElement.hpp
STD_SRC     := standalone/hyprcube3d_standalone.cpp

# Prefer -std=c++23 when supported, fall back to -std=c++2b for older GCC
CXX23_FLAG  := $(shell $(CXX) -std=c++23 -x c++ -E /dev/null >/dev/null 2>&1 && echo -std=c++23 || echo -std=c++2b)
CXXFLAGS    := -shared -fPIC --no-gnu-unique -O2 $(CXX23_FLAG) -Wno-narrowing -Isrc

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
  PKG_HYPR    := $(shell pkg-config --cflags hyprland 2>/dev/null)
  PKG_EXTRA   := $(shell pkg-config --cflags pixman-1 libdrm glesv2 2>/dev/null)
  INCLUDES    := $(PKG_HYPR) $(PKG_EXTRA)
endif

.PHONY: all standalone clean install install-standalone

all: $(TARGET)

$(TARGET): $(SRCS) $(HDRS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET) $(INCLUDES)

standalone: $(STANDALONE)

$(STANDALONE): $(STD_SRC)
	$(CXX) -O2 -std=c++17 $(STD_SRC) -o $(STANDALONE) -ldl -lm

clean:
	rm -f $(TARGET) $(TARGET).new $(STANDALONE)

install: $(TARGET)
	install -Dm755 $(TARGET) "$(HOME)/.local/share/hyprland-plugins/$(TARGET)"

install-standalone: $(STANDALONE)
	install -Dm755 $(STANDALONE) "$(HOME)/.local/bin/$(STANDALONE)"
