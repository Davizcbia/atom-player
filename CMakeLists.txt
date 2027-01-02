cmake_minimum_required(VERSION 3.24)
project(AtomPlayer VERSION 0.2.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(/utf-8 /permissive- /W3 /Zc:__cplusplus)
# Where models, egg, textures and logos are looked for when they are not beside the program. -DATOM_PORTABLE=ON (packages): only beside it.
option(ATOM_PORTABLE "for a package: no folder of this computer in the program" OFF)
if(NOT ATOM_PORTABLE)
    set(ATOM_HOME ${CMAKE_CURRENT_SOURCE_DIR})
endif()
add_compile_definitions(NOMINMAX UNICODE _UNICODE WIN32_LEAN_AND_MEAN ATOM_ROOT="${ATOM_HOME}")
find_package(Qt6 6.10 REQUIRED COMPONENTS Gui GuiPrivate Network ShaderTools)
qt_standard_project_setup(REQUIRES 6.10)

set(ORT ${CMAKE_CURRENT_SOURCE_DIR}/third/onnxruntime/onnxruntime-win-x64-1.32.0 CACHE PATH "ONNX Runtime for Windows x64 (the folder with include and lib)")
# C++/WinRT headers of the Windows SDK (they are not on the default include path)
if(DEFINED ENV{WindowsSdkDir} AND DEFINED ENV{WindowsSDKVersion})
    set(CPPWINRT_DEFAULT "$ENV{WindowsSdkDir}Include/$ENV{WindowsSDKVersion}cppwinrt")
else()
    set(CPPWINRT_DEFAULT "C:/Program Files (x86)/Windows Kits/10/Include/10.0.26100.0/cppwinrt")
endif()
set(CPPWINRT ${CPPWINRT_DEFAULT} CACHE PATH "C++/WinRT headers")

qt_add_executable(AtomPlayer WIN32
    src/main.cpp src/Stage.h src/Stage.cpp src/Calm.h src/Calm.cpp src/Screen.h src/Screen.cpp src/Words.h src/Words.cpp src/Panel.h src/Panel.cpp src/Notice.h src/Notice.cpp src/Pace.h src/Pace.cpp src/PaceMost.inc src/Update.h src/Update.cpp src/Cover.h src/Cover.cpp src/Depth.h src/Depth.cpp src/Conductor.h src/Conductor.cpp src/Wall.h src/Wall.cpp src/Signs.h src/Signs.cpp src/Solid.h src/Solid.cpp src/Film.h src/Film.cpp src/FilmKeys.inc src/Bird.h src/Bird.cpp src/Dawn.h src/Dawn.cpp src/Discs.h src/Discs.cpp src/Vec.h src/Body.h src/Body.cpp src/Figures.h src/Figures.cpp src/Sculpt.h src/Sculpt.cpp src/Embers.h src/Embers.cpp src/Phoenix.h src/Phoenix.cpp src/GoBack.h src/GoBack.cpp src/Dome.h src/DomeShot.h src/Dome.cpp src/DomePlaces.cpp src/DomeDirector.h src/DomeDirector.cpp src/SongSound.h src/SongSound.cpp src/Recall.h src/Recall.cpp
    src/Players.h src/Players.cpp src/Desk.h src/Desk.cpp src/Ear.h src/Ear.cpp src/Beats.h src/Beats.cpp src/Drums.h src/Drums.cpp src/Grid.h src/Grid.cpp src/Song.h src/Song.cpp src/LogoFetch.h src/LogoFetch.cpp src/Letters.h src/Letters.cpp src/Icon.h icon/atom.rc)
qt_add_shaders(AtomPlayer shaders PREFIX "/" GLSL "430" NOMSL PRECOMPILE FILES
    shaders/sim.comp shaders/start.comp shaders/paint.comp shaders/atom.vert shaders/atom.frag shaders/mask.vert shaders/mask.frag shaders/full.vert shaders/lay.vert shaders/lay.frag shaders/light.frag shaders/fade.frag shaders/down.frag shaders/glow.frag shaders/final.frag shaders/panel.frag shaders/pane.frag shaders/sand.frag shaders/calm_sum.frag shaders/calm.frag shaders/notice.frag
    shaders/room.frag shaders/screen.vert shaders/screen.frag shaders/rock.vert shaders/rock.frag
    shaders/film_cloud.frag shaders/film_body.frag shaders/film_thread.vert shaders/film_thread.frag shaders/film_sheet.vert shaders/film_sheet.frag shaders/film_aurora.frag shaders/film_over.frag shaders/film_down.frag shaders/film_up.frag shaders/film_final.frag
    shaders/ph_heaven.frag shaders/ph_sky.frag shaders/ph_eye.frag shaders/dw_body.vert shaders/dw_body.frag shaders/dw_light.vert shaders/dw_light.frag shaders/dw_plume.vert shaders/dw_plume.frag shaders/dw_strand.vert shaders/dw_strand.frag shaders/dw_ribbon.frag shaders/ph_cloud.frag shaders/ph_scan.frag shaders/ph_volume.frag shaders/ph_turn.frag shaders/ph_wisp.vert shaders/ph_wisp.frag shaders/ph_lay.frag shaders/ph_over.frag shaders/ph_feather.vert shaders/ph_feather.frag shaders/ph_feather_z.frag shaders/ph_skin.vert shaders/ph_skin.frag shaders/ph_final.frag shaders/ph_disc.vert shaders/ph_disc.frag
    shaders/gb_wave.frag shaders/gb_cloth.vert shaders/gb_cloth.frag shaders/gb_side.vert shaders/gb_side.frag shaders/gb_sky.frag shaders/gb_grain.comp shaders/gb_sum.comp shaders/gb_mix.frag shaders/gb_final.frag
    shaders/dm_gate.comp shaders/dm_vault.comp shaders/dm_giant.comp shaders/dm_bolt.comp shaders/dm_pillar.comp shaders/dm_cocoon.comp shaders/dm_gates.comp shaders/dm_crater.comp shaders/dm_silk.comp shaders/dm_lamps.comp shaders/dm_planets.comp shaders/dm_neon.comp shaders/dm_nave.comp shaders/dm_fire.comp shaders/dm_portal.comp shaders/dm_sum.comp shaders/dm_solid.vert shaders/dm_solid.frag shaders/dm_mix.frag shaders/dm_final.frag
    shaders/em_trail.comp shaders/em_move.comp shaders/em_sum.comp shaders/em_star.comp shaders/em_night.comp shaders/em_air.frag shaders/em_deep.frag shaders/em_deep2.frag)
file(GLOB THUMBS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS thumbs/*.jpg thumbs/loops/*.jpg) # the side bar's little pictures of the scenes
qt_add_resources(AtomPlayer thumbs PREFIX "/" FILES ${THUMBS})
target_include_directories(AtomPlayer PRIVATE ${ORT}/include)
target_link_libraries(AtomPlayer PRIVATE Qt6::Gui Qt6::GuiPrivate Qt6::Network ${ORT}/lib/onnxruntime.lib mmdevapi ole32 windowsapp dwmapi dxgi d3d11)
set(ATOM_VERSION ${PROJECT_VERSION}) # stands in project() above
if(ATOM_TRIAL_VERSION) # for trying out updates
    set(ATOM_VERSION ${ATOM_TRIAL_VERSION})
endif()
set_source_files_properties(src/Update.cpp PROPERTIES COMPILE_DEFINITIONS ATOM_VERSION="${ATOM_VERSION}")
target_include_directories(AtomPlayer PRIVATE "${CPPWINRT}")
add_executable(beattest EXCLUDE_FROM_ALL tools/beattest.cpp src/Beats.cpp src/Drums.cpp) # only when asked for
add_executable(beattrain EXCLUDE_FROM_ALL tools/beattrain.cpp)
qt_add_executable(AMPlayerFake MANUAL_FINALIZATION tools/fakeplayer.cpp) # for tests: tells Windows it plays songs whose covers come late
set_target_properties(AMPlayerFake PROPERTIES EXCLUDE_FROM_ALL ON)
target_link_libraries(AMPlayerFake PRIVATE Qt6::Gui windowsapp winmm)
target_include_directories(AMPlayerFake PRIVATE "${CPPWINRT}")
add_executable(titlefake EXCLUDE_FROM_ALL tools/titlefake.cpp) # for tests: a music program's window title and a silent sound
target_link_libraries(titlefake PRIVATE winmm)
target_compile_definitions(titlefake PRIVATE UNICODE _UNICODE)
set_target_properties(titlefake PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS /ENTRY:wmainCRTStartup")
qt_add_executable(hush tools/hush.cpp src/Ear.cpp src/Players.cpp src/Beats.cpp src/Drums.cpp src/Grid.cpp)
target_include_directories(hush PRIVATE ${ORT}/include)
target_link_libraries(hush PRIVATE Qt6::Gui mmdevapi ole32 ${ORT}/lib/onnxruntime.lib)
add_custom_command(TARGET AtomPlayer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ORT}/lib/onnxruntime.dll $<TARGET_FILE_DIR:AtomPlayer>/onnxruntime.dll)
