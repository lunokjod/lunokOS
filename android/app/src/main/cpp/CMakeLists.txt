# The native part of the Android app of the emulator (docs/85): the same system the PC emulator
# runs — kernel, Lua, the portable libraries, the emulator HAL and the host PAL — and SDL2's own
# Android port for the window, all in one shared library that SDLActivity starts through SDL_main.
cmake_minimum_required(VERSION 3.22)
project(lunokOS_android C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)

set(LUNOK_ROOT ${CMAKE_CURRENT_LIST_DIR}/../../../../..)
if(NOT DEFINED LUNOK_SDL2_DIR)
  set(LUNOK_SDL2_DIR ${LUNOK_ROOT}/build/android/SDL2)
endif()

# SDL2 as its android-project template does it: a subproject of the app, shared, because
# SDLActivity loads `libSDL2.so` before `libmain.so`.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
add_subdirectory(${LUNOK_SDL2_DIR} sdl2 EXCLUDE_FROM_ALL)

# The libraries the emulator environment of `platformio.ini` compiles (docs/85). Their include and
# src directories are both on the path, as PlatformIO does, and warnings are not errors here: the
# per-library flags of `library.json` cannot be given to one target that also carries Lua.
set(LUNOK_LIBS alarms epub hal hal_emulator img inflate ink json kernel lua luabind lz4 pal pal_host qr rle ttf zip)

set(LUNOK_INCLUDES)
set(LUNOK_SOURCES ${LUNOK_ROOT}/src/board_link.cpp)
foreach(lib ${LUNOK_LIBS})
  if(EXISTS ${LUNOK_ROOT}/lib/${lib}/include)
    list(APPEND LUNOK_INCLUDES ${LUNOK_ROOT}/lib/${lib}/include)
  endif()
  if(EXISTS ${LUNOK_ROOT}/lib/${lib}/src)
    list(APPEND LUNOK_INCLUDES ${LUNOK_ROOT}/lib/${lib}/src)
  endif()
  file(GLOB lib_sources CONFIGURE_DEPENDS
    ${LUNOK_ROOT}/lib/${lib}/src/*.cpp
    ${LUNOK_ROOT}/lib/${lib}/src/*.c)
  list(APPEND LUNOK_SOURCES ${lib_sources})
endforeach()

# The bridge of the app: the battery of the phone, from Java to the `android-device` model, the HTTP
# client of the phone for the pages the apps ask for and its GNSS for the sky (docs/85).
list(APPEND LUNOK_SOURCES
  ${CMAKE_CURRENT_LIST_DIR}/android_device.cpp
  ${CMAKE_CURRENT_LIST_DIR}/android_gps.cpp
  ${CMAKE_CURRENT_LIST_DIR}/android_http.cpp
  ${CMAKE_CURRENT_LIST_DIR}/android_notifications.cpp
  ${CMAKE_CURRENT_LIST_DIR}/android_launcher.cpp
  ${CMAKE_CURRENT_LIST_DIR}/android_access.cpp
  ${CMAKE_CURRENT_LIST_DIR}/android_clip.cpp
  ${CMAKE_CURRENT_LIST_DIR}/android_log.cpp
  ${CMAKE_CURRENT_LIST_DIR}/android_mic.cpp)

add_library(main SHARED ${LUNOK_SOURCES})

target_include_directories(main PRIVATE ${LUNOK_INCLUDES})

# The same definitions the emulator environment carries in `platformio.ini` (docs/85).
target_compile_definitions(main PRIVATE
  LUNOK_GUI_SDL=1
  LUNOK_GUI_BY_DEFAULT=1
  LUNOK_HOME_APP="home_eink"
  LUNOK_DISK_DIR="build/disk/emulator"
  # **The room of a POST on the phone**: half a megabyte, the same the emulator of the PC carries, because the session of
  # a conversation travels in that body and so does the sound of a recording —sixteen thousand hertz for fifteen seconds
  # are four hundred and eighty thousand bytes— (27/12/2026, docs/30, docs/86).
  LUNOK_POST_CAP=524288)

target_compile_options(main PRIVATE -Wall -Wextra)

target_link_libraries(main SDL2::SDL2 log)
