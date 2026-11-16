cmake_minimum_required(VERSION 3.21)
project(Game_SE LANGUAGES C CXX)

if(APPLE)
    enable_language(OBJC)
endif()

option(GAME_SE_SHARED_DEPS "Build GLFW and GLEW as shared libraries" OFF)
option(GAME_SE_BUILD_TESTS "Build the offline Korean font smoke test" OFF)

# GLFW uses a native compatibility context. GLEW 2.2 on Linux uses GLX.
set(OpenGL_GL_PREFERENCE LEGACY)
find_package(OpenGL REQUIRED)
if(UNIX AND NOT APPLE)
    set(GLFW_BUILD_X11 ON)
    set(GLFW_BUILD_WAYLAND OFF)
endif()
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_BUILD_DOCS OFF)
set(GLFW_INSTALL OFF)
set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "Use static MSVC runtime for GLFW" FORCE)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

if(GAME_SE_SHARED_DEPS)
    set(GLFW_LIBRARY_TYPE SHARED CACHE STRING "Game_SE GLFW library type" FORCE)
    set(game_glew_type SHARED)
else()
    set(GLFW_LIBRARY_TYPE STATIC CACHE STRING "Game_SE GLFW library type" FORCE)
    set(game_glew_type STATIC)
endif()
add_subdirectory(ThirdParty/glfw-3.4 EXCLUDE_FROM_ALL)

add_library(game_glew ${game_glew_type} ThirdParty/glew-2.2.0/src/glew.c)
target_include_directories(game_glew PUBLIC ThirdParty/glew-2.2.0/include)
target_compile_definitions(game_glew PUBLIC GLEW_NO_GLU)
target_link_libraries(game_glew PUBLIC OpenGL::GL PRIVATE ${CMAKE_DL_LIBS})
if(WIN32)
    set_target_properties(game_glew PROPERTIES OUTPUT_NAME glew32)
endif()
if(GAME_SE_SHARED_DEPS)
    target_compile_definitions(game_glew PRIVATE GLEW_BUILD)
else()
    target_compile_definitions(game_glew PUBLIC GLEW_STATIC)
endif()

add_executable(SimpleGame
    BaseProject_SE/SimpleGame/SimpleGame.cpp
    BaseProject_SE/SimpleGame/OpenGLRenderer.cpp)
target_compile_features(SimpleGame PRIVATE cxx_std_17)
set_target_properties(SimpleGame PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS OFF)
target_include_directories(SimpleGame PRIVATE ThirdParty/stb)
target_link_libraries(SimpleGame PRIVATE glfw game_glew)
if(WIN32)
    target_link_libraries(SimpleGame PRIVATE gdi32 user32 psapi)
    if(GAME_SE_SHARED_DEPS)
        target_compile_definitions(SimpleGame PRIVATE GLFW_DLL)
    endif()
endif()
if(MSVC)
    target_compile_options(SimpleGame PRIVATE /utf-8)
    target_compile_options(glfw PRIVATE /utf-8)
endif()
if(APPLE)
    set_target_properties(SimpleGame PROPERTIES INSTALL_RPATH "@loader_path")
elseif(UNIX)
    set_target_properties(SimpleGame PROPERTIES INSTALL_RPATH "$ORIGIN")
endif()

set(resource_root "${CMAKE_CURRENT_SOURCE_DIR}/resource")
file(GLOB runtime_sprites CONFIGURE_DEPENDS "${resource_root}/city_modular_v1/runtime/*.rgba")
if(NOT runtime_sprites OR NOT EXISTS "${resource_root}/fonts/NotoSansKR.ttf")
    message(FATAL_ERROR "Bundled game resources are missing. Restore resource/ from the repository.")
endif()
add_custom_target(GameResources
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:SimpleGame>/resource/city_modular_v1/runtime"
            "$<TARGET_FILE_DIR:SimpleGame>/resource/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${runtime_sprites}
            "$<TARGET_FILE_DIR:SimpleGame>/resource/city_modular_v1/runtime"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${resource_root}/fonts/NotoSansKR.ttf" "${resource_root}/fonts/OFL.txt"
            "$<TARGET_FILE_DIR:SimpleGame>/resource/fonts"
    VERBATIM)
add_dependencies(SimpleGame GameResources)

install(TARGETS SimpleGame RUNTIME DESTINATION .)
if(GAME_SE_SHARED_DEPS)
    install(TARGETS glfw game_glew RUNTIME DESTINATION . LIBRARY DESTINATION .)
endif()
install(FILES ${runtime_sprites} DESTINATION resource/city_modular_v1/runtime)
install(FILES "${resource_root}/fonts/NotoSansKR.ttf" "${resource_root}/fonts/OFL.txt"
        DESTINATION resource/fonts)
install(FILES ThirdParty/THIRD_PARTY_NOTICES.txt DESTINATION .)
install(FILES ThirdParty/glfw-3.4/LICENSE.md DESTINATION licenses RENAME GLFW-LICENSE.md)
install(FILES ThirdParty/glew-2.2.0/LICENSE.txt DESTINATION licenses RENAME GLEW-LICENSE.txt)
install(FILES ThirdParty/stb/LICENSE DESTINATION licenses RENAME stb-LICENSE.txt)

if(GAME_SE_BUILD_TESTS)
    enable_testing()
    add_executable(PortableFontChecks BaseProject_SE/Tests/PortableFontChecks.cpp)
    target_compile_features(PortableFontChecks PRIVATE cxx_std_17)
    target_include_directories(PortableFontChecks PRIVATE ThirdParty/stb)
    if(MSVC)
        target_compile_options(PortableFontChecks PRIVATE /utf-8)
    endif()
    add_test(NAME portable_korean_font COMMAND PortableFontChecks
             WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
