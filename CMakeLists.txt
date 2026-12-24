cmake_minimum_required(VERSION 3.24)
project(AtomPlayer VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(/utf-8 /permissive- /W3 /Zc:__cplusplus)
add_compile_definitions(NOMINMAX UNICODE _UNICODE WIN32_LEAN_AND_MEAN ATOM_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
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
    src/main.cpp src/Stage.h src/Stage.cpp src/Screen.h src/Screen.cpp src/Panel.h src/Panel.cpp src/Cover.h src/Cover.cpp src/Depth.h src/Depth.cpp src/Conductor.h src/Conductor.cpp src/Wall.h src/Wall.cpp src/Signs.h src/Signs.cpp src/Solid.h src/Solid.cpp src/Film.h src/Film.cpp src/SongSound.h src/SongSound.cpp
    src/Players.h src/Players.cpp src/Desk.h src/Desk.cpp src/Ear.h src/Ear.cpp src/Beats.h src/Beats.cpp src/Song.h src/Song.cpp src/LogoFetch.h src/LogoFetch.cpp src/Letters.h src/Letters.cpp src/Icon.h icon/atom.rc)
qt_add_shaders(AtomPlayer shaders PREFIX "/" GLSL "430" NOMSL PRECOMPILE FILES
    shaders/sim.comp shaders/paint.comp shaders/atom.vert shaders/atom.frag shaders/mask.vert shaders/mask.frag shaders/full.vert shaders/lay.vert shaders/lay.frag shaders/light.frag shaders/fade.frag shaders/down.frag shaders/glow.frag shaders/final.frag shaders/panel.frag shaders/pane.frag
    shaders/room.frag shaders/screen.vert shaders/screen.frag shaders/rock.vert shaders/rock.frag
    shaders/film_cloud.frag shaders/film_body.frag shaders/film_thread.vert shaders/film_thread.frag shaders/film_sheet.vert shaders/film_sheet.frag shaders/film_aurora.frag shaders/film_over.frag shaders/film_down.frag shaders/film_up.frag shaders/film_final.frag)
target_include_directories(AtomPlayer PRIVATE ${ORT}/include)
target_link_libraries(AtomPlayer PRIVATE Qt6::Gui Qt6::GuiPrivate Qt6::Network ${ORT}/lib/onnxruntime.lib mmdevapi ole32 windowsapp dwmapi dxgi d3d11)
target_include_directories(AtomPlayer PRIVATE "${CPPWINRT}")
add_executable(beattest EXCLUDE_FROM_ALL tools/beattest.cpp src/Beats.cpp) # only when asked for
add_executable(beattrain EXCLUDE_FROM_ALL tools/beattrain.cpp)
qt_add_executable(AMPlayerFake MANUAL_FINALIZATION tools/fakeplayer.cpp) # for tests: tells Windows it plays songs whose covers come late
set_target_properties(AMPlayerFake PROPERTIES EXCLUDE_FROM_ALL ON)
target_link_libraries(AMPlayerFake PRIVATE Qt6::Gui windowsapp winmm)
target_include_directories(AMPlayerFake PRIVATE "${CPPWINRT}")
add_executable(titlefake EXCLUDE_FROM_ALL tools/titlefake.cpp) # for tests: a music program's window title and a silent sound
target_link_libraries(titlefake PRIVATE winmm)
target_compile_definitions(titlefake PRIVATE UNICODE _UNICODE)
set_target_properties(titlefake PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS /ENTRY:wmainCRTStartup")
qt_add_executable(hush tools/hush.cpp src/Ear.cpp src/Players.cpp src/Beats.cpp)
target_link_libraries(hush PRIVATE Qt6::Gui mmdevapi ole32)
add_custom_command(TARGET AtomPlayer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ORT}/lib/onnxruntime.dll $<TARGET_FILE_DIR:AtomPlayer>/onnxruntime.dll)
