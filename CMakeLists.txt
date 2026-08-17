cmake_minimum_required(VERSION 3.20)
project(AviMoji LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "AviMoji is a Windows-only plugin")
endif()

add_library(AviMoji SHARED src/plugin.cpp src/decorator.cpp src/color_dialog.cpp
  src/font_dialog.cpp)
target_compile_features(AviMoji PRIVATE cxx_std_17)
target_include_directories(AviMoji PRIVATE src vendor/aviutl_plugin_sdk/filter)
target_compile_definitions(AviMoji PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(AviMoji PRIVATE comctl32 comdlg32)
set_target_properties(AviMoji PROPERTIES PREFIX "" SUFFIX ".auf")

add_custom_target(AviMojiTextureScripts ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/script"
  COMMAND ${CMAKE_COMMAND}
          -DINPUT=${CMAKE_SOURCE_DIR}/script/AviMojiTexture.anm
          -DOUTPUT=${CMAKE_BINARY_DIR}/script/AviMojiTexture.anm
          -P "${CMAKE_SOURCE_DIR}/cmake/CopyScript.cmake"
  COMMAND ${CMAKE_COMMAND}
          -DINPUT=${CMAKE_SOURCE_DIR}/script/AviMojiTexture.lua
          -DOUTPUT=${CMAKE_BINARY_DIR}/script/AviMojiTexture.lua
          -P "${CMAKE_SOURCE_DIR}/cmake/CopyScript.cmake"
  SOURCES script/AviMojiTexture.anm script/AviMojiTexture.lua
  VERBATIM)
add_dependencies(AviMoji AviMojiTextureScripts)

if(MINGW)
  target_link_options(AviMoji PRIVATE "-static" "-static-libgcc" "-static-libstdc++" "-Wl,--kill-at")
endif()

enable_testing()
add_executable(decorator_tests tests/decorator_tests.cpp src/decorator.cpp)
target_compile_features(decorator_tests PRIVATE cxx_std_17)
target_include_directories(decorator_tests PRIVATE src)
add_test(NAME decorator_tests COMMAND decorator_tests)
