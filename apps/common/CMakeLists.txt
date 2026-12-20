# Shared by the desktop apps: SDL3 (window, audio, input) and the Vulkan line renderer.
# Needs the Vulkan SDK (headers, loader and the glslc shader compiler).

if(ANDROID)
  # The NDK has the Vulkan headers and loader in its sysroot, and glslc in shader-tools.
  find_library(VIB_VULKAN_LIBRARY vulkan REQUIRED)
  if(NOT TARGET Vulkan::Vulkan)
    add_library(Vulkan::Vulkan INTERFACE IMPORTED)
    target_link_libraries(Vulkan::Vulkan INTERFACE "${VIB_VULKAN_LIBRARY}")
  endif()
  file(GLOB vib_ndk_shader_tools "${ANDROID_NDK}/shader-tools/*")
  find_program(VIB_GLSLC glslc PATHS ${vib_ndk_shader_tools} NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED)
else()
  find_package(Vulkan REQUIRED)
  # The Steam Frame's build (S.3) runs in Valve's sniper SDK, which has no glslc: there
  # the shaders come compiled already (glslc -mfmt=c, by tools/package/build-frame.sh's caller).
  set(VIB_SHADER_INC_DIR "" CACHE PATH "Folder with line.vert.inc and line.frag.inc already compiled (glslc -mfmt=c); empty: compile them with glslc")
  if(NOT VIB_SHADER_INC_DIR)
    find_program(VIB_GLSLC glslc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" REQUIRED)
  endif()
endif()

include(FetchContent)
if(ANDROID)  # SDL's Java side loads libSDL3.so, then our libmain.so
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  set(VIB_SDL SDL3::SDL3-shared)
else()
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(VIB_SDL SDL3::SDL3-static)
endif()
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-3.2.26
  GIT_SHALLOW TRUE
  EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(SDL3)

# Each GLSL shader becomes a C array of SPIR-V words that line_renderer.cpp includes.
set(shader_out "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${shader_out}")
set(shader_incs)
foreach(name line.vert line.frag)
  set(src "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}")
  set(inc "${shader_out}/${name}.inc")
  if(VIB_SHADER_INC_DIR)
    configure_file("${VIB_SHADER_INC_DIR}/${name}.inc" "${inc}" COPYONLY)
  else()
    add_custom_command(OUTPUT "${inc}"
      COMMAND "${VIB_GLSLC}" -mfmt=c -o "${inc}" "${src}"
      DEPENDS "${src}" VERBATIM
      COMMENT "Compiling shader ${name}")
  endif()
  list(APPEND shader_incs "${inc}")
endforeach()

add_library(vib_render STATIC line_renderer.cpp ${shader_incs})
target_include_directories(vib_render PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${shader_out}")
target_link_libraries(vib_render PUBLIC ${VIB_SDL} PRIVATE vib_warnings Vulkan::Vulkan)

# The player's own music: MP3, FLAC, WAV and AIFF (dr_mp3, dr_flac and dr_wav by David
# Reid, public domain or MIT-0), pinned to one commit; Apple Lossless with Apple's own
# decoder (Apache 2.0), pinned too; Ogg Vorbis with stb_vorbis (public domain or MIT)
# and Opus with libopus (BSD), pinned; DSD with our own code; AAC with the system's
# decoder (Windows' Media Foundation, Android's NDK media library).
FetchContent_Declare(dr_libs
  GIT_REPOSITORY https://github.com/mackron/dr_libs.git
  GIT_TAG e381981afa52800b9a3864df548353ff67252fbc
  SOURCE_SUBDIR no-build)  # headers only: fetched, not built
FetchContent_Declare(alac
  GIT_REPOSITORY https://github.com/macosforge/alac.git
  GIT_TAG c38887c5c5e64a4b31108733bd79ca9b2496d987
  SOURCE_SUBDIR no-build)  # its own makefile is not used: built below
FetchContent_Declare(stb
  GIT_REPOSITORY https://github.com/nothings/stb.git
  GIT_TAG 033efa1bcb750136ac98e997d53833b758e0089b
  SOURCE_SUBDIR no-build)  # stb_vorbis.c only, built below
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(opus
  GIT_REPOSITORY https://github.com/xiph/opus.git
  GIT_TAG ddbe48383984d56acd9e1ab6a090c54ca6b735a6  # v1.5.2
  EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(dr_libs alac stb opus)
enable_language(C)  # (the ALAC decoder is partly C)
set(alac_codec "${alac_SOURCE_DIR}/codec")
add_library(vib_alac STATIC
  "${alac_codec}/ALACDecoder.cpp" "${alac_codec}/ALACBitUtilities.c" "${alac_codec}/EndianPortable.c"
  "${alac_codec}/ag_dec.c" "${alac_codec}/dp_dec.c" "${alac_codec}/matrix_dec.c")
target_include_directories(vib_alac SYSTEM PUBLIC "${alac_codec}")
# Its byte-order code knows little-endian only by x86 compiler names; every target here
# (x64 with MSVC, ARM64) is little-endian.
target_compile_definitions(vib_alac PRIVATE TARGET_RT_LITTLE_ENDIAN=1)
# Their code is not ours to warn about.
if(MSVC)
  target_compile_options(vib_alac PRIVATE /W0 /WX-)
else()
  target_compile_options(vib_alac PRIVATE -w -Wno-error)
endif()
add_library(vib_vorbis STATIC vorbis.c)  # (on its own: our warning flags are not for C)
target_include_directories(vib_vorbis PRIVATE "${stb_SOURCE_DIR}")
if(MSVC)
  target_compile_options(vib_vorbis PRIVATE /W0 /WX-)
else()
  target_compile_options(vib_vorbis PRIVATE -w -Wno-error)
endif()
add_library(vib_music STATIC music_file.cpp music_alac.cpp music_dsd.cpp music_ogg.cpp music_aac.cpp decoders.cpp)
target_include_directories(vib_music PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(vib_music SYSTEM PRIVATE "${dr_libs_SOURCE_DIR}" "${stb_SOURCE_DIR}")
target_link_libraries(vib_music PRIVATE vib_warnings vib_alac vib_vorbis opus)
if(WIN32)
  target_link_libraries(vib_music PRIVATE mfplat mfreadwrite mfuuid ole32)
elseif(ANDROID)
  target_link_libraries(vib_music PRIVATE mediandk)
endif()
if(MSVC)
  set_source_files_properties(decoders.cpp PROPERTIES COMPILE_OPTIONS "/W0;/WX-")
else()
  set_source_files_properties(decoders.cpp PROPERTIES COMPILE_OPTIONS "-w;-Wno-error")
endif()

# Headsets through OpenXR (the Khronos loader, built static). On by default on
# Windows, where PC headsets run; the Quest's own build comes later.
if(WIN32 OR ANDROID)
  set(vib_vr_default ON)
else()
  set(vib_vr_default OFF)
endif()
option(VIB_VR "Build headset support (OpenXR)" ${vib_vr_default})
if(VIB_VR)
  set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(BUILD_API_LAYERS OFF CACHE BOOL "" FORCE)
  set(BUILD_CONFORMANCE_TESTS OFF CACHE BOOL "" FORCE)
  set(BUILD_SDK_TESTS OFF CACHE BOOL "" FORCE)
  set(DYNAMIC_LOADER OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(OpenXR
    GIT_REPOSITORY https://github.com/KhronosGroup/OpenXR-SDK.git
    GIT_TAG release-1.1.65
    GIT_SHALLOW TRUE
    EXCLUDE_FROM_ALL)
  FetchContent_MakeAvailable(OpenXR)
  # The OpenXR loader picks the DLL C runtime for its static library; the Windows
  # download (the package preset) links the runtime in everywhere, so it must match.
  if(MSVC AND DEFINED CMAKE_MSVC_RUNTIME_LIBRARY AND TARGET openxr_loader)
    set_target_properties(openxr_loader PROPERTIES MSVC_RUNTIME_LIBRARY "${CMAKE_MSVC_RUNTIME_LIBRARY}")
  endif()
  add_library(vib_xr STATIC xr_display.cpp ${shader_incs})
  target_include_directories(vib_xr PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${shader_out}")
  target_link_libraries(vib_xr PUBLIC vib_render PRIVATE vib_warnings Vulkan::Vulkan OpenXR::openxr_loader)
  target_compile_definitions(vib_xr PUBLIC VIB_VR=1)
endif()
