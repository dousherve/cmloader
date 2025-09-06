cmake_minimum_required(VERSION 3.16)
project(cmloader VERSION 1.1.12)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Platform-specific optimizations
if(APPLE)
    # macOS specific settings
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
endif()

# Find required packages
find_package(PkgConfig REQUIRED)

# Handle library detection across platforms
if(APPLE)
    # On macOS, help find Homebrew libraries
    set(ENV{PKG_CONFIG_PATH} "/usr/local/lib/pkgconfig:/usr/local/opt/curl/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}")
endif()

# Use pkg-config for both protobuf and curl to get all dependencies
pkg_check_modules(PROTOBUF REQUIRED protobuf)
pkg_check_modules(CURL REQUIRED libcurl)

# Find protoc executable
find_program(Protobuf_PROTOC_EXECUTABLE protoc)

# Generate protobuf files in proto directory to match source expectations
set(PROTO_SRC ${CMAKE_CURRENT_SOURCE_DIR}/proto/response.proto)
set(PROTO_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/proto/response.pb.cc)
set(PROTO_HDRS ${CMAKE_CURRENT_SOURCE_DIR}/proto/response.pb.h)

add_custom_command(
    OUTPUT ${PROTO_SRCS} ${PROTO_HDRS}
    COMMAND ${Protobuf_PROTOC_EXECUTABLE}
    ARGS --proto_path=${CMAKE_CURRENT_SOURCE_DIR} --cpp_out=${CMAKE_CURRENT_SOURCE_DIR} proto/response.proto
    DEPENDS ${PROTO_SRC}
    COMMENT "Running protobuf compiler"
    VERBATIM
)

# Source files
set(SOURCES
    src/main.cpp
    src/loader.cpp
    src/exporter.cpp
    src/utils.cpp
    ${PROTO_SRCS}
)

# Create executable
add_executable(cmloader ${SOURCES})

# Include directories
target_include_directories(cmloader PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}  # for proto/ directory in source
    ${CMAKE_CURRENT_BINARY_DIR}  # for generated protobuf files
    ${CURL_INCLUDE_DIRS}
)

# Link libraries
target_link_libraries(cmloader 
    ${PROTOBUF_LIBRARIES}
    ${CURL_LIBRARIES}
)

# Add threading support
find_package(Threads REQUIRED)
target_link_libraries(cmloader Threads::Threads)

# Compiler flags
target_compile_options(cmloader PRIVATE ${CURL_CFLAGS_OTHER})

# Install rules
install(TARGETS cmloader DESTINATION bin)

# Optional: Create a pkg-config file
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmloader.pc.in
    ${CMAKE_CURRENT_BINARY_DIR}/cmloader.pc
    @ONLY
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/cmloader.pc
        DESTINATION lib/pkgconfig)