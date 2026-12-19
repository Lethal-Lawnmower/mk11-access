cmake_minimum_required(VERSION 3.20)
project(mk11_access C CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(MINHOOK third_party/minhook/src/buffer.c third_party/minhook/src/hook.c third_party/minhook/src/trampoline.c third_party/minhook/src/hde/hde64.c)

# The game loads dinput8.dll from its own folder; everything lives in there.
add_library(dinput8 SHARED
  src/audio.cpp src/button_line.cpp src/controls.cpp src/crash_log.cpp src/currency.cpp src/document.cpp src/fight_cues.cpp src/fight_reader.cpp src/gear.cpp src/kard.cpp src/hooks.cpp src/lessons.cpp src/log.cpp
  src/main.cpp src/move_list.cpp src/paged_document.cpp src/practice.cpp src/reader.cpp src/screens.cpp src/settings.cpp src/settings_menu.cpp
  src/speech.cpp src/text.cpp src/tones.cpp src/dinput8.def
  src/krypt/havok_tag.cpp src/krypt/kinds.cpp src/krypt/krypt.cpp src/krypt/krypt_map.cpp src/krypt/map_file.cpp src/krypt/navigator.cpp src/krypt/noises.cpp src/krypt/package.cpp
  src/krypt/scene.cpp src/krypt/spatial_sound.cpp src/krypt/walk_map.cpp ${MINHOOK})
set_target_properties(dinput8 PROPERTIES PREFIX "")
target_link_libraries(dinput8 PRIVATE ole32 uuid winmm)

add_executable(load_test tests/load_test.cpp)
add_executable(site_test tests/site_test.cpp ${MINHOOK})
add_executable(crash_log_test tests/crash_log_test.cpp src/crash_log.cpp)
add_executable(stop_test tests/stop_test.cpp src/speech.cpp src/log.cpp)
target_link_libraries(stop_test PRIVATE ole32)
add_executable(spatial_test tests/spatial_test.cpp src/krypt/spatial_sound.cpp src/log.cpp)
add_executable(krypt_live_test tests/krypt_live_test.cpp src/krypt/havok_tag.cpp src/krypt/kinds.cpp src/krypt/krypt.cpp src/krypt/krypt_map.cpp src/krypt/map_file.cpp src/krypt/navigator.cpp
  src/krypt/noises.cpp src/krypt/package.cpp src/krypt/scene.cpp src/krypt/spatial_sound.cpp src/krypt/walk_map.cpp src/log.cpp)
add_executable(krypt_map_test tests/krypt_map_test.cpp src/krypt/havok_tag.cpp src/krypt/kinds.cpp src/krypt/krypt_map.cpp src/krypt/map_file.cpp src/krypt/package.cpp src/krypt/scene.cpp src/krypt/walk_map.cpp src/log.cpp)
set_source_files_properties(tests/crash_log_test.cpp PROPERTIES COMPILE_OPTIONS -O0)

foreach(target dinput8 load_test site_test crash_log_test stop_test spatial_test krypt_map_test krypt_live_test)
  target_include_directories(${target} PRIVATE src third_party/minhook/include third_party/prism/include third_party/steamaudio/include)
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0601)
  target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
  target_link_options(${target} PRIVATE -static)
endforeach()
target_link_options(load_test PRIVATE -municode)
target_link_options(site_test PRIVATE -municode)
target_link_options(spatial_test PRIVATE -municode)
target_link_options(krypt_map_test PRIVATE -municode)
target_link_options(krypt_live_test PRIVATE -municode)
