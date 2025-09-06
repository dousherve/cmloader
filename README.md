# cmloader - AI generated C++ Port of mloader

A C++ port of [mloader](https://github.com/hurlenko/mloader), a command-line tool to download manga from MANGA Plus. The whole port was made using Claude Code, and most of the code I didn't read. I just wanted to try Claude Code. *Not tested on Windows*.

## Features

- Download manga chapters and titles from MANGA Plus
- Support for different image qualities (super_high, high, low)
- Export as raw images or CBZ archives
- Chapter filtering and range selection
- Cross-platform support (Linux, macOS, Windows)

## Dependencies

- C++17 compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.16+ (recommended) or Make
- Protocol Buffers (libprotobuf-dev)
- libcurl (libcurl4-openssl-dev)
- pkg-config

### Ubuntu/Debian

```bash
sudo apt-get install build-essential cmake pkg-config libprotobuf-dev protobuf-compiler libcurl4-openssl-dev
```

### macOS

```bash
brew install cmake protobuf curl pkg-config
```

### Windows

Install dependencies via vcpkg:

```bash
vcpkg install protobuf curl
```

## Building

Both build systems handle cross-platform dependencies automatically.

### Using Makefile (Recommended for Development)

```bash
# Build (auto-detects platform and finds dependencies)
make

# Clean build
make clean && make
```

### Using CMake (Recommended for Distribution)

```bash
mkdir build
cd build
cmake ..
make -j$(nproc)
```

### Platform Support
- **macOS**: Auto-detects Homebrew paths, prefers clang++
- **Linux**: Uses system pkg-config paths, prefers g++
- **Windows**: Install dependencies via vcpkg

## Usage

```bash
./cmloader [OPTIONS] URLS...

Options:
  -o, --out <directory>     Save directory (default: mloader_downloads)
  -r, --raw                 Save raw images
  -q, --quality <quality>   Image quality: super_high, high, low (default: super_high)
  -s, --split               Split combined images
  -c, --chapter <id>        Chapter id (can be repeated)
  -t, --title <id>          Title id (can be repeated)
  -b, --begin <num>         Minimal chapter to try to download (default: 0)
  -e, --end <num>           Maximal chapter to try to download
  -l, --last               Download only the last chapter for title
  --chapter-title          Include chapter titles in filenames
  --chapter-subdir         Save raw images in sub directory by chapter
  -h, --help               Show this help message
```

## Installation

### Using CMake

```bash
cd build
sudo make install
```

### Using Makefile

```bash
sudo make install
```

## Project Structure

```
cmloader/
├── CMakeLists.txt      # CMake build configuration
├── Makefile           # Alternative build system
├── README.md          # This file
├── cmloader.pc.in     # pkg-config template
├── include/           # Header files
│   ├── constants.hpp
│   ├── exporter.hpp
│   ├── loader.hpp
│   └── utils.hpp
├── proto/             # Protocol Buffer definitions
│   └── response.proto
├── src/               # Source files
│   ├── exporter.cpp
│   ├── loader.cpp
│   ├── main.cpp
│   └── utils.cpp
└── test/             # Test files (future)
```

## Differences from Python Version

- Uses libcurl instead of Python requests for HTTP operations
- Uses Protocol Buffers C++ API instead of Python bindings
- Simplified CBZ export (basic implementation without full zip support)
- Command-line parsing implemented manually instead of using Click
- Memory management handled explicitly with smart pointers
- Static typing throughout

## Notes

- The CBZ export functionality is simplified in this port. For full zip support, consider integrating libzip
- Error handling could be enhanced with more specific exception types
- The HTTP session could benefit from connection pooling and retry logic
- Consider adding configuration file support for common settings

## License

This project maintains the same GPLv3 license as the original mloader.
