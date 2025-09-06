# Simple Makefile for cmloader
# For a more robust build system, use CMake

# Detect OS
UNAME_S := $(shell uname -s)

# Compiler (prefer clang++ on macOS, g++ on Linux)
ifeq ($(UNAME_S),Darwin)
    CXX ?= clang++
else
    CXX ?= g++
endif

CXXFLAGS = -std=c++17 -Wall -Wextra -O2
INCLUDES = -Iinclude -I. -Iproto

# Dependencies
PROTOC = protoc
PKG_CONFIG = pkg-config

# Libraries - handle platform-specific paths
ifeq ($(UNAME_S),Darwin)
    # macOS with Homebrew
    BREW_PREFIX := $(shell brew --prefix 2>/dev/null || echo /usr/local)
    PKG_CONFIG_PATH := $(BREW_PREFIX)/lib/pkgconfig:$(BREW_PREFIX)/opt/curl/lib/pkgconfig
    export PKG_CONFIG_PATH
    LIBS = $(shell $(PKG_CONFIG) --libs protobuf libcurl) -pthread
else
    # Linux
    LIBS = $(shell $(PKG_CONFIG) --libs protobuf libcurl) -pthread
endif

# Protobuf generation
PROTO_DIR = proto
PROTO_SRC = $(PROTO_DIR)/response.proto
PROTO_CC = $(PROTO_DIR)/response.pb.cc
PROTO_H = $(PROTO_DIR)/response.pb.h

# Source files
SRCDIR = src
SOURCES = $(wildcard $(SRCDIR)/*.cpp)
OBJECTS = $(SOURCES:.cpp=.o) $(PROTO_CC:.cc=.o)

# Target
TARGET = cmloader

.PHONY: all clean protobuf

all: protobuf $(TARGET)

protobuf: $(PROTO_CC) $(PROTO_H)

$(PROTO_CC) $(PROTO_H): $(PROTO_SRC)
	$(PROTOC) --cpp_out=. $(PROTO_SRC)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LIBS)

%.o: %.cpp $(PROTO_H)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(PROTO_CC:.cc=.o): $(PROTO_CC)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET) $(PROTO_CC) $(PROTO_H) mloader_downloads *.cbz

install: $(TARGET)
ifeq ($(UNAME_S),Darwin)
	# macOS install (no -D flag)
	mkdir -p $(DESTDIR)/usr/local/bin
	install $(TARGET) $(DESTDIR)/usr/local/bin/$(TARGET)
else
	# Linux install
	install -D $(TARGET) $(DESTDIR)/usr/local/bin/$(TARGET)
endif

.SUFFIXES: .cpp .o
