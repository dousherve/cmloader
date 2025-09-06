# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

cmloader is a C++ port of the Python mloader tool for downloading manga from mangaplus. It uses libcurl for HTTP operations, Protocol Buffers for API response parsing, and implements proper ZIP format for CBZ comic book archives.

## Build Commands

Both build systems now handle cross-platform dependencies automatically:

### Makefile Build (Recommended for Development)
```bash
# Clean and build (auto-detects macOS/Linux, handles Homebrew paths)
make clean && make

# Generate only protobuf files
make protobuf

# Install system-wide
sudo make install
```

### CMake Build (Recommended for Distribution)
```bash
# Clean build
rm -rf build && mkdir build && cd build
cmake .. && make -j$(nproc)

# Install
sudo make install
```

### Cross-Platform Features
- **Auto-detection**: Makefile detects macOS vs Linux automatically
- **Homebrew support**: Both systems find Homebrew libraries on macOS
- **Compiler selection**: Prefers clang++ on macOS, g++ on Linux
- **Library resolution**: Uses pkg-config with platform-specific paths

### Testing Downloads
```bash
# Test with a specific chapter ID
./cmloader -c 1013146 -r

# Test CBZ export
./cmloader -c 1013146 -o test_output
```

## Core Architecture

### Three-Layer Design
1. **MangaLoader** (loader.hpp/cpp) - Core download orchestration and API communication
2. **ExporterBase hierarchy** (exporter.hpp/cpp) - Output format abstraction (Raw images vs CBZ archives)
3. **Utility layer** (utils.hpp/cpp, constants.hpp) - String processing, path handling, enums

### Key Type Constraints
- All IDs use `uint32_t` to match protobuf definitions (not int)
- PageIndex uses `std::variant<int, std::pair<int, int>>` for single pages vs double-page spreads
- MangaList is `std::unordered_map<uint32_t, std::unordered_set<uint32_t>>` (Title ID → Chapter IDs)

### HTTP Session Management
MangaLoader contains a private HttpSession class (forward-declared) using RAII pattern with libcurl. The destructor is explicitly declared public to handle unique_ptr destruction of forward-declared types.

### Export Strategy Pattern
ExporterBase defines the interface with two implementations:
- **RawExporter**: Direct file system writes to individual image files
- **CBZExporter**: Collects entries in memory, writes proper ZIP format with CRC32 checksums at close()

### CBZ Implementation Details
CBZExporter implements full ZIP format specification including:
- Local file headers with CRC32 checksums
- Central directory structure
- End-of-central-directory record
- Uses standard CRC32 lookup table for performance

### Protobuf Integration
- response.proto defines the mangaplus API response format
- Generated files go to proto/ directory
- Forward declarations used in headers to minimize compilation dependencies
- API URLs: `/api/manga_viewer` for chapters, `/api/title_detailV3` for title metadata

### Caching Strategy
MangaLoader maintains in-memory caches for API responses to avoid redundant network calls:
- `page_cache_`: Maps chapter IDs to MangaViewer responses
- `title_cache_`: Maps title IDs to TitleDetailView responses

## Important Implementation Notes

### Build System Quirks
- Makefile uses `--cpp_out=.` for protobuf generation (not `--cpp_out=proto`)
- Both CMake and Makefile supported; Makefile preferred for active development
- Clean target removes generated protobuf files

### Image Decryption
Images are XOR-encrypted with hex keys provided in API responses. The decrypt_image() method performs byte-wise XOR with the key pattern.

### File Naming Convention
Follows manga naming scheme: `Title Name - c001 (web) - p000 [Extra Info].ext`
- Chapter numbers padded to 3 digits with 'c' prefix (or 'd' for 1000+)
- Page numbers padded to 3 digits with 'p' prefix
- Double pages use range format: `p001-002`

### URL Parsing
Supports mangaplus URLs in format: `https://mangaplus.shueisha.co.jp/{viewer|titles}/{id}`
- `viewer/` URLs specify individual chapters
- `titles/` URLs specify entire manga series