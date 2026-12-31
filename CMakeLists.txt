cmake_minimum_required(VERSION 3.25)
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

# The enclosing project may bring its own elib. polyglot uses only <elib/error.h>.
include(FetchContent)
if(NOT TARGET elib::elib)
  FetchContent_Declare(elib
    GIT_REPOSITORY https://github.com/senkivvadym/elib.git
    GIT_TAG v2.10.0
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(elib)
endif()

add_library(polyglot INTERFACE)
target_link_libraries(polyglot INTERFACE elib::elib)

target_compile_features(polyglot INTERFACE cxx_std_23)
# Other projects get the headers as system headers, so their compiler reports no warnings about them.
set(polyglot_include_kind)
if(NOT PROJECT_IS_TOP_LEVEL)
  set(polyglot_include_kind SYSTEM)
endif()
target_include_directories(polyglot ${polyglot_include_kind} INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)

# The pages of the public API, only on demand: cmake --build build --target polyglot_docs
if(PROJECT_IS_TOP_LEVEL)
  find_package(Doxygen QUIET)
  if(DOXYGEN_FOUND)
    set(DOXYGEN_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/docs")
    set(DOXYGEN_STRIP_FROM_PATH "${PROJECT_SOURCE_DIR}/include")
    set(DOXYGEN_STRIP_FROM_INC_PATH "${PROJECT_SOURCE_DIR}/include")
    set(DOXYGEN_FILE_PATTERNS *.hpp *.md)
    set(DOXYGEN_USE_MDFILE_AS_MAINPAGE README.md)
    set(DOXYGEN_MARKDOWN_ID_STYLE GITHUB)
    set(DOXYGEN_JAVADOC_AUTOBRIEF YES)
    set(DOXYGEN_QUIET YES)

    # Only names with a comment appear. A wrong @param is an error, but a wrong name behind @tparam or @retval is not.
    set(DOXYGEN_EXCLUDE_SYMBOLS polyglot::detail polyglot::*::detail polyglot::check polyglot::traits)
    set(DOXYGEN_HIDE_UNDOC_CLASSES YES)
    set(DOXYGEN_HIDE_UNDOC_MEMBERS YES)
    set(DOXYGEN_WARN_IF_UNDOCUMENTED NO)
    set(DOXYGEN_WARN_AS_ERROR FAIL_ON_WARNINGS)

    doxygen_add_docs(polyglot_docs docs/groups.dox include README.md)
  endif()
endif()

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
endif()
if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
  FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(Catch2)

  list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
  include(Catch)

  # Applications use these levels, so the tests must show what they report. C4459 depends on the global names of a program.
  if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(polyglot_warnings /W4 /wd4459)
  else()
    set(polyglot_warnings -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
  endif()

  add_executable(polyglot_tests
    tests/compile_check.cpp
    tests/error.cpp
    tests/error_calls.cpp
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
    tests/decoder_markers.cpp
    tests/decoder_bytes.cpp
    tests/decoder_size.cpp
    tests/decoder_value.cpp
    tests/decoder_enum.cpp
    tests/decoder_tuple.cpp
    tests/decoder_list.cpp
    tests/decoder_delimited.cpp
    tests/decoder_quoted.cpp
    tests/decoder_enclosure.cpp
    tests/decoder_closed.cpp
    tests/decoder_nested.cpp
    tests/decoder_reserved.cpp
    tests/decoder_ending.cpp
    tests/decoder_length.cpp
    tests/decoder_checksum.cpp
    tests/decoder_callback.cpp
    tests/decoder_contents.cpp
    tests/decoder_partial.cpp
    tests/decoder_optional.cpp
    tests/encoder_frame.cpp
    tests/encoder_value.cpp
    tests/encoder_length.cpp
    tests/encoder_tuple.cpp
    tests/encoder_optional.cpp
    tests/encoder_quoted.cpp
    tests/encoder_list.cpp
    tests/encoder_width.cpp
    tests/encoder_contents.cpp
    tests/encoder_round_trip.cpp)
  target_link_libraries(polyglot_tests PRIVATE polyglot Catch2::Catch2WithMain)
  target_compile_options(polyglot_tests PRIVATE ${polyglot_warnings})
  target_compile_definitions(polyglot_tests PRIVATE
    "POLYGLOT_PROJECT_VERSION=\"${PROJECT_VERSION}\""
    POLYGLOT_PROJECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    POLYGLOT_PROJECT_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    POLYGLOT_PROJECT_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    POLYGLOT_PROJECT_VERSION_TWEAK=${POLYGLOT_VERSION_TWEAK})
  catch_discover_tests(polyglot_tests)

  include(cmake/CompileChecks.cmake)
endif()
