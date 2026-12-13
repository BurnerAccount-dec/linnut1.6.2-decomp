cmake_minimum_required(VERSION 3.10)
project(ab_engine C CXX)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(ab_game src/game/collision_damage.cpp src/game/frame_update.cpp)
target_include_directories(ab_game PUBLIC src)

enable_testing()
add_executable(ab_tests tests/collision_damage_test.cpp)
target_link_libraries(ab_tests ab_game)
add_test(NAME collision_damage COMMAND ab_tests)
add_executable(ab_frame_tests tests/frame_update_test.cpp)
target_link_libraries(ab_frame_tests ab_game)
add_test(NAME frame_update COMMAND ab_frame_tests)

# Lua 5.1 with float numbers (see third_party/lua/luaconf.h)
file(GLOB LUA_SOURCES third_party/lua/*.c)
add_library(lua51 STATIC ${LUA_SOURCES})
target_include_directories(lua51 PUBLIC third_party/lua)

# Box2D 2.1.1 with the exe's constants (third_party/box2d/Box2D/Common/b2Settings.h): Angry Birds Classic and Seasons.
file(GLOB_RECURSE BOX2D_SOURCES third_party/box2d/Box2D/*.cpp)
add_library(box2d STATIC ${BOX2D_SOURCES})
target_include_directories(box2d PUBLIC third_party/box2d)
# (4.9) AngryBirds.exe 1.6.2 was built with Visual C++ 2010 for x86 without SSE: its Box2D does its arithmetic on the x87 unit (fld / fmul / fstp at
# 0x4e49f0, 0x4e4410, 0x4e8e80 ...), whose rounding differs from SSE's. A 32-bit Visual C++ build compiles this Box2D the same way (/arch:IA32);
# a 64-bit build has no x87 code generation and keeps SSE.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
  target_compile_options(box2d PRIVATE /arch:IA32)
endif()

# Box2D 2.2.0 with the same constants: Angry Birds Rio and onwards. Its names carry a suffix (third_party/box2d22/Box2D/Common/b2Rename.h),
# so both versions can be in one executable.
file(GLOB_RECURSE BOX2D22_SOURCES third_party/box2d22/Box2D/*.cpp)
add_library(box2d22 STATIC ${BOX2D22_SOURCES})
target_include_directories(box2d22 PUBLIC third_party/box2d22)
# Box2D 2.2.0 asserts in b2World::SolveTOI when a contact between two static bodies is left over after a body was made static (the game
# does that with setObjectParameter(name, 2, 0)). The release exe has its asserts off and skips such a contact, so do the same here.
target_compile_definitions(box2d22 PRIVATE NDEBUG)
if(MSVC)
  target_compile_definitions(box2d22 PRIVATE NOMINMAX)
endif()

# Box2D 2.3.0 with the game builds' constants: Angry Birds 8.0.3 (its arm64 exe has b2MotorJoint, which 2.3.0 added). Names carry the _v23 suffix.
file(GLOB_RECURSE BOX2D23_SOURCES third_party/box2d23/Box2D/*.cpp)
add_library(box2d23 STATIC ${BOX2D23_SOURCES})
target_include_directories(box2d23 PUBLIC third_party/box2d23)
target_compile_definitions(box2d23 PRIVATE NDEBUG)
if(MSVC)
  target_compile_definitions(box2d23 PRIVATE NOMINMAX)
endif()

# the physics world: the shared part, and the Box2D part once for each version
add_library(ab_physics_b2v21 STATIC src/physics/physics_world_b2.cpp)
target_include_directories(ab_physics_b2v21 PUBLIC src)
target_link_libraries(ab_physics_b2v21 PRIVATE box2d PUBLIC ab_game)
add_library(ab_physics_b2v22 STATIC src/physics/physics_world_b2.cpp)
target_compile_definitions(ab_physics_b2v22 PRIVATE AB_BOX2D_V22)
target_include_directories(ab_physics_b2v22 PUBLIC src)
target_link_libraries(ab_physics_b2v22 PRIVATE box2d22 PUBLIC ab_game)
add_library(ab_physics_b2v23 STATIC src/physics/physics_world_b2.cpp)
target_compile_definitions(ab_physics_b2v23 PRIVATE AB_BOX2D_V22 AB_BOX2D_V23)
target_include_directories(ab_physics_b2v23 PUBLIC src)
target_link_libraries(ab_physics_b2v23 PRIVATE box2d23 PUBLIC ab_game)
add_library(ab_physics src/physics/physics_world.cpp)
target_include_directories(ab_physics PUBLIC src)
target_link_libraries(ab_physics PUBLIC ab_physics_b2v21 ab_physics_b2v22 ab_physics_b2v23 ab_game)

add_executable(ab_physics_tests tests/physics_world_test.cpp)
target_link_libraries(ab_physics_tests ab_physics)
add_test(NAME physics_world COMMAND ab_physics_tests)

add_library(ab_audio src/audio/audio_mixer.cpp third_party/stb/stb_vorbis.c)   # (4.6) Ogg Vorbis: Angry Birds 8.0.3 keeps its sounds as .ogg
target_include_directories(ab_audio PUBLIC src third_party/minimp3)
if(MSVC)
  target_compile_definitions(ab_audio PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
  target_compile_options(ab_audio PRIVATE /wd4267 /wd4244)   # warnings inside the third-party decoder
endif()
add_executable(ab_audio_tests tests/audio_controls_test.cpp)
target_link_libraries(ab_audio_tests ab_audio)
add_test(NAME audio_controls COMMAND ab_audio_tests)
# Lua source the engine carries (the 1.6.2 editor, see script_host.cpp): written out as a byte array at build time, so editing a script always rebuilds it
function(embed_lua_file input symbol output)
  add_custom_command(OUTPUT ${output}
    COMMAND ${CMAKE_COMMAND} -DINPUT=${input} -DSYMBOL=${symbol} -DOUTPUT=${output} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_lua.cmake
    DEPENDS ${input} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_lua.cmake
    COMMENT "Embedding ${symbol}")
endfunction()
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/editor_classic.lua kEditorClassicLua ${CMAKE_CURRENT_BINARY_DIR}/generated/editor_classic_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/hatchery_natives.lua kHatcheryNativesLua ${CMAKE_CURRENT_BINARY_DIR}/generated/hatchery_natives_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/space_natives.lua kSpaceNativesLua ${CMAKE_CURRENT_BINARY_DIR}/generated/space_natives_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/space_editor.lua kSpaceEditorLua ${CMAKE_CURRENT_BINARY_DIR}/generated/space_editor_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/motion.lua kMotionLua ${CMAKE_CURRENT_BINARY_DIR}/generated/motion_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/fallback/CompoImage.lua kCompoImageLua ${CMAKE_CURRENT_BINARY_DIR}/generated/compo_image_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/fallback/InvisibleButton.lua kInvisibleButtonLua ${CMAKE_CURRENT_BINARY_DIR}/generated/invisible_button_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/fallback/editorjointPage.luac kEditorJointPageLua ${CMAKE_CURRENT_BINARY_DIR}/generated/editor_joint_page_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/fallback/overlayPage.luac kOverlayPageLua ${CMAKE_CURRENT_BINARY_DIR}/generated/overlay_page_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/fallback/page.luac kPageLua ${CMAKE_CURRENT_BINARY_DIR}/generated/page_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/fallback/item.luac kItemLua ${CMAKE_CURRENT_BINARY_DIR}/generated/item_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/joint_page.lua kJointPageLua ${CMAKE_CURRENT_BINARY_DIR}/generated/joint_page_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/friends_server.lua kFriendsServerLua ${CMAKE_CURRENT_BINARY_DIR}/generated/friends_server_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/friends2_natives.lua kFriends2NativesLua ${CMAKE_CURRENT_BINARY_DIR}/generated/friends2_natives_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/stella_natives.lua kStellaNativesLua ${CMAKE_CURRENT_BINARY_DIR}/generated/stella_natives_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/seasons6_natives.lua kSeasons6NativesLua ${CMAKE_CURRENT_BINARY_DIR}/generated/seasons6_natives_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/achievements_page.lua kAchievementsPageLua ${CMAKE_CURRENT_BINARY_DIR}/generated/achievements_page_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/coins_language.lua kCoinsLanguageLua ${CMAKE_CURRENT_BINARY_DIR}/generated/coins_language_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/registration_dialog.lua kRegistrationDialogLua ${CMAKE_CURRENT_BINARY_DIR}/generated/registration_dialog_lua.cpp)
embed_lua_file(${CMAKE_CURRENT_SOURCE_DIR}/src/lua/piggybank.png kPiggyBankPng ${CMAKE_CURRENT_BINARY_DIR}/generated/piggybank_png.cpp)

add_library(ab_lua src/lua/save_states.cpp src/lua/aes.cpp src/lua/sevenzip.cpp src/lua/dec_folder.cpp src/lua/lua_api.cpp src/lua/script_host.cpp src/lua/lua_frame_host.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/editor_classic_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/hatchery_natives_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/space_natives_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/space_editor_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/motion_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/compo_image_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/invisible_button_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/editor_joint_page_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/overlay_page_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/joint_page_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/friends_server_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/friends2_natives_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/stella_natives_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/seasons6_natives_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/achievements_page_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/coins_language_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/registration_dialog_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/piggybank_png.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/page_lua.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated/item_lua.cpp)
target_include_directories(ab_lua PUBLIC src)
target_link_libraries(ab_lua PUBLIC lua51 ab_game)
if(WIN32)
  target_link_libraries(ab_lua PUBLIC ws2_32)
endif()

add_library(ab_engine src/engine/game_platform.cpp src/engine/level_writer.cpp src/engine/sprite_sheet.cpp src/engine/png_decoder.cpp src/engine/apk_extract.cpp src/engine/font.cpp src/engine/render_soft.cpp src/engine/shaders.cpp)
target_include_directories(ab_engine PUBLIC src third_party/stb)
target_link_libraries(ab_engine PUBLIC ab_lua ab_physics ab_audio ab_video)

add_executable(ab_script_boot tests/script_boot_test.cpp)
target_link_libraries(ab_script_boot ab_lua)

add_executable(ab_lua_frame_tests tests/lua_frame_host_test.cpp)
target_link_libraries(ab_lua_frame_tests ab_lua)
add_test(NAME lua_frame_host COMMAND ab_lua_frame_tests)

add_executable(ab_level_test tests/level_test.cpp)
target_link_libraries(ab_level_test ab_engine)

add_executable(ab_sprite_sheet_tests tests/sprite_sheet_test.cpp)
target_link_libraries(ab_sprite_sheet_tests ab_engine)
add_test(NAME sprite_sheet COMMAND ab_sprite_sheet_tests ${CMAKE_SOURCE_DIR}/tests/data)

add_executable(ab_level_writer_tests tests/level_writer_test.cpp)
target_link_libraries(ab_level_writer_tests ab_engine)
add_test(NAME level_writer COMMAND ab_level_writer_tests)

add_executable(ab_png_tests tests/png_decoder_test.cpp)
target_link_libraries(ab_png_tests ab_engine)

add_executable(ab_alpha_tests tests/alpha_test.cpp)
target_link_libraries(ab_alpha_tests ab_engine)
add_test(NAME alpha COMMAND ab_alpha_tests)

add_executable(ab_render_test tests/render_test.cpp src/engine/input.cpp)
target_link_libraries(ab_render_test ab_engine)

# The window: SDL2 + OpenGL 1.x. SDL2 is taken from the system if CMake finds it, otherwise it is
# downloaded and built statically (needs internet on the first configure). -DAB_BUILD_WINDOW=OFF skips it.
option(AB_BUILD_WINDOW "Build the angrybirds window executable (needs SDL2)" ON)
if(AB_BUILD_WINDOW)
  find_package(SDL2 CONFIG QUIET)
  if(NOT SDL2_FOUND)
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(sdl2 URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz)
    FetchContent_MakeAvailable(sdl2)
  endif()
  add_library(ab_input src/engine/input.cpp)
  target_include_directories(ab_input PUBLIC src)
  target_link_libraries(ab_input PUBLIC lua51)
  add_executable(angrybirds src/window/main.cpp src/window/gl_backend.cpp src/window/exe_replace.cpp)
  target_link_libraries(angrybirds PRIVATE ab_engine ab_input)
  set_target_properties(angrybirds PROPERTIES OUTPUT_NAME AngryBirdsEngine)   # the file is AngryBirdsEngine.exe, the target keeps its name
  if(WIN32)   # 3.9: a window program: no command prompt flashes up when config.lua says console = false (main.cpp opens one when it is wanted)
    if(MSVC)
      target_link_options(angrybirds PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    else()
      target_link_options(angrybirds PRIVATE -mwindows)
    endif()
  endif()
  if(TARGET SDL2::SDL2-static)
    target_link_libraries(angrybirds PRIVATE SDL2::SDL2-static)
  elseif(TARGET SDL2-static)
    target_link_libraries(angrybirds PRIVATE SDL2-static)
  else()
    target_link_libraries(angrybirds PRIVATE SDL2::SDL2)
  endif()
endif()

# v2.2: the video of playVideo. h264bsd (Apache-2.0 / MIT, third_party/h264bsd/LICENSE.md) decodes baseline H.264; video_player.cpp reads the MP4.
file(GLOB H264_SOURCES third_party/h264bsd/*.c)
add_library(h264bsd STATIC ${H264_SOURCES})
target_include_directories(h264bsd PUBLIC third_party/h264bsd)
if(MSVC)
  target_compile_definitions(h264bsd PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(h264bsd PRIVATE /wd4244 /wd4267 /wd4018 /wd4146 /wd4090)
endif()
add_library(ab_video src/video/video_player.cpp src/video/video_audio.cpp)
target_include_directories(ab_video PUBLIC src)
target_link_libraries(ab_video PUBLIC h264bsd)
if(MSVC)
  target_compile_definitions(ab_video PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()
add_executable(ab_video_test tests/video_test.cpp)
target_link_libraries(ab_video_test ab_video)
add_test(NAME video COMMAND ab_video_test)

# Game definition file for the Windows Games Explorer, built from the editable
# files in extras/gdf. -DAB_GDF_RETAIL=ON makes "Angry Birds.gdf" with the
# retail game's ID, to put in place of the retail file.
option(AB_GDF_RETAIL "Build the .gdf as a replacement for the retail Angry Birds.gdf" OFF)
if(AB_GDF_RETAIL)
  set(AB_GDF_GAME_ID "{18E2DDC1-866A-4E7E-87F9-9CC7ED443594}")
  set(AB_GDF_NAME "Angry Birds")
  set(AB_GDF_FILE "Angry Birds")
else()
  set(AB_GDF_GAME_ID "{6B1E3F52-4C2A-4D8E-9A71-3F0C5D2B8E14}")
  set(AB_GDF_NAME "Angry Birds Engine")
  set(AB_GDF_FILE "AngryBirdsEngine")
endif()
set(AB_GDF_SRC ${CMAKE_CURRENT_SOURCE_DIR}/extras/gdf)
set(AB_GDF_DIR ${CMAKE_CURRENT_BINARY_DIR}/gdf)
configure_file(${AB_GDF_SRC}/game.gdf.xml ${AB_GDF_DIR}/game.gdf.xml @ONLY)
configure_file(${AB_GDF_SRC}/gdf.rc ${AB_GDF_DIR}/gdf.rc @ONLY)
if(MSVC)
  add_library(ab_gdf MODULE ${AB_GDF_DIR}/gdf.rc)
  set_target_properties(ab_gdf PROPERTIES OUTPUT_NAME "${AB_GDF_FILE}" PREFIX "" SUFFIX ".gdf"
    LINKER_LANGUAGE C LINK_FLAGS "/NOENTRY")
  set_property(SOURCE ${AB_GDF_DIR}/gdf.rc APPEND PROPERTY OBJECT_DEPENDS
    ${AB_GDF_DIR}/game.gdf.xml ${AB_GDF_SRC}/thumbnail.png ${AB_GDF_SRC}/icon.ico)
endif()
