cmake_minimum_required(VERSION 3.20)

project(mood_music_generator_cpp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(MOODMUSIC_BUILD_TESTS "Build unit/integration tests" ON)
option(MOODMUSIC_ENABLE_RTMIDI "Enable RtMidi output if available" ON)
set(
  MOODMUSIC_RTMIDI_SOURCE_DIR
  ""
  CACHE PATH
  "Path to RtMidi source directory containing RtMidi.cpp and RtMidi.h"
)

if(MSVC)
  add_compile_options(/W4 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include(FetchContent)

FetchContent_Declare(
  nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(
  cpp_httplib
  GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
  GIT_TAG v0.16.3
)

FetchContent_MakeAvailable(nlohmann_json cpp_httplib)

find_package(Threads REQUIRED)

add_library(moodmusic_core STATIC
  src/model.cpp
  src/predictor.cpp
  src/utils.cpp
  api/routes.cpp
  api/server.cpp
)

target_include_directories(moodmusic_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(moodmusic_core
  PUBLIC
    Threads::Threads
    nlohmann_json::nlohmann_json
    httplib::httplib
)

if(MOODMUSIC_ENABLE_RTMIDI)
  if(NOT MOODMUSIC_RTMIDI_SOURCE_DIR)
    set(_moodmusic_auto_rtmidi "C:/Users/USER/Downloads/rtmidi-master/rtmidi-master")
    if(EXISTS "${_moodmusic_auto_rtmidi}/RtMidi.cpp" AND EXISTS "${_moodmusic_auto_rtmidi}/RtMidi.h")
      set(
        MOODMUSIC_RTMIDI_SOURCE_DIR
        "${_moodmusic_auto_rtmidi}"
        CACHE PATH
        "Path to RtMidi source directory containing RtMidi.cpp and RtMidi.h"
        FORCE
      )
      message(STATUS "Auto-detected RtMidi source at: ${MOODMUSIC_RTMIDI_SOURCE_DIR}")
    endif()
  endif()

  set(_moodmusic_rtmidi_enabled FALSE)

  if(MOODMUSIC_RTMIDI_SOURCE_DIR AND
     EXISTS "${MOODMUSIC_RTMIDI_SOURCE_DIR}/RtMidi.cpp" AND
     EXISTS "${MOODMUSIC_RTMIDI_SOURCE_DIR}/RtMidi.h")
    add_library(moodmusic_rtmidi STATIC
      "${MOODMUSIC_RTMIDI_SOURCE_DIR}/RtMidi.cpp"
    )

    target_include_directories(moodmusic_rtmidi PUBLIC
      "${MOODMUSIC_RTMIDI_SOURCE_DIR}"
    )

    if(WIN32)
      target_compile_definitions(moodmusic_rtmidi PUBLIC __WINDOWS_MM__)
      target_link_libraries(moodmusic_rtmidi PUBLIC winmm)
    elseif(APPLE)
      target_compile_definitions(moodmusic_rtmidi PUBLIC __MACOSX_CORE__)
      find_library(COREMIDI_FRAMEWORK CoreMIDI)
      find_library(COREAUDIO_FRAMEWORK CoreAudio)
      find_library(COREFOUNDATION_FRAMEWORK CoreFoundation)
      target_link_libraries(moodmusic_rtmidi
        PUBLIC
          ${COREMIDI_FRAMEWORK}
          ${COREAUDIO_FRAMEWORK}
          ${COREFOUNDATION_FRAMEWORK}
      )
    endif()

    target_link_libraries(moodmusic_core PUBLIC moodmusic_rtmidi)
    target_compile_definitions(moodmusic_core PUBLIC MOODMUSIC_HAS_RTMIDI=1)

    set(_moodmusic_rtmidi_enabled TRUE)
    message(STATUS "RtMidi integrated from source: ${MOODMUSIC_RTMIDI_SOURCE_DIR}")
  endif()

  if(NOT _moodmusic_rtmidi_enabled)
    find_path(RTMIDI_INCLUDE_DIR NAMES RtMidi.h rtmidi/RtMidi.h)
    find_library(RTMIDI_LIBRARY NAMES rtmidi RtMidi)

    if(RTMIDI_INCLUDE_DIR AND RTMIDI_LIBRARY)
      target_include_directories(moodmusic_core PUBLIC ${RTMIDI_INCLUDE_DIR})
      target_link_libraries(moodmusic_core PUBLIC ${RTMIDI_LIBRARY})
      target_compile_definitions(moodmusic_core PUBLIC MOODMUSIC_HAS_RTMIDI=1)
      message(STATUS "RtMidi found via system library: live MIDI playback ENABLED")
      set(_moodmusic_rtmidi_enabled TRUE)
    endif()
  endif()

  if(NOT _moodmusic_rtmidi_enabled)
    message(STATUS "RtMidi not found: live MIDI playback DISABLED (generation still available)")
  endif()
endif()

add_executable(mood_music_app src/main.cpp)
target_link_libraries(mood_music_app PRIVATE moodmusic_core)

if(MOODMUSIC_BUILD_TESTS)
  enable_testing()

  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
  )

  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

  FetchContent_MakeAvailable(googletest)

  add_executable(moodmusic_tests tests/test_model.cpp)
  target_link_libraries(moodmusic_tests PRIVATE moodmusic_core GTest::gtest_main)

  include(GoogleTest)
  gtest_discover_tests(moodmusic_tests)
endif()
