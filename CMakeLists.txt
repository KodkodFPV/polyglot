cmake_minimum_required(VERSION 3.24)
project(polyglot VERSION 1.0.0 LANGUAGES CXX)

set(POLYGLOT_VERSION_TWEAK "${PROJECT_VERSION_TWEAK}")
if(POLYGLOT_VERSION_TWEAK STREQUAL "")
  set(POLYGLOT_VERSION_TWEAK 0)
endif()

configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.hpp.in"
  "${CMAKE_CURRENT_SOURCE_DIR}/include/polyglot/version.hpp"
  @ONLY
)

add_library(polyglot INTERFACE)

target_compile_features(polyglot INTERFACE cxx_std_23)
target_include_directories(polyglot INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
endif()
if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
  include(FetchContent)
  FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(Catch2)

  list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
  include(Catch)

  add_executable(polyglot_tests
    tests/compile_check.cpp
    tests/codec_contract.cpp
    tests/codec_binary_le_integer.cpp
    tests/codec_binary_le_float.cpp
    tests/codec_binary_be_integer.cpp
    tests/codec_binary_be_float.cpp
    tests/codec_ascii_decimal.cpp
    tests/codec_ascii_hexadecimal.cpp
    tests/codec_ascii_binary.cpp
    tests/codec_ascii_float.cpp
    tests/codec_ascii_text.cpp
    tests/frame_data.cpp
    tests/schema_traits.cpp
    tests/schema_structure.cpp
    tests/schema_constraints.cpp
    tests/schema_conversion.cpp
    tests/parser_markers.cpp
    tests/parser_bytes.cpp
    tests/parser_size.cpp
    tests/parser_value.cpp
    tests/parser_enum.cpp
    tests/parser_tuple.cpp
    tests/parser_list.cpp
    tests/parser_delimited.cpp
    tests/parser_quoted.cpp
    tests/parser_enclosure.cpp
    tests/parser_closed.cpp
    tests/parser_nested.cpp
    tests/parser_reserved.cpp
    tests/parser_ending.cpp
    tests/parser_length.cpp
    tests/parser_checksum.cpp
    tests/parser_callback.cpp
    tests/parser_contents.cpp
    tests/parser_partial.cpp
    tests/writer_frame.cpp
    tests/writer_value.cpp
    tests/writer_length.cpp
    tests/writer_tuple.cpp
    tests/writer_quoted.cpp
    tests/writer_list.cpp
    tests/writer_width.cpp
    tests/writer_contents.cpp
    tests/writer_round_trip.cpp)
  target_link_libraries(polyglot_tests PRIVATE polyglot Catch2::Catch2WithMain)
  target_compile_definitions(polyglot_tests PRIVATE
    "POLYGLOT_PROJECT_VERSION=\"${PROJECT_VERSION}\""
    POLYGLOT_PROJECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    POLYGLOT_PROJECT_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    POLYGLOT_PROJECT_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    POLYGLOT_PROJECT_VERSION_TWEAK=${POLYGLOT_VERSION_TWEAK})
  catch_discover_tests(polyglot_tests)

  include(cmake/CompileChecks.cmake)
endif()
