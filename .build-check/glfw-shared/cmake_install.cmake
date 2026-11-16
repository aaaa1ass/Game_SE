# Install script for directory: C:/Users/C221-15/Documents/GitHub/Game_SE

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "C:/Program Files/Game_SE")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Release")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  if(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Dd][Ee][Bb][Uu][Gg])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE EXECUTABLE FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/Debug/SimpleGame.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE EXECUTABLE FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/Release/SimpleGame.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Mm][Ii][Nn][Ss][Ii][Zz][Ee][Rr][Ee][Ll])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE EXECUTABLE FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/MinSizeRel/SimpleGame.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ww][Ii][Tt][Hh][Dd][Ee][Bb][Ii][Nn][Ff][Oo])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE EXECUTABLE FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/RelWithDebInfo/SimpleGame.exe")
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  if(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Dd][Ee][Bb][Uu][Gg])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE SHARED_LIBRARY FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/Debug/glfw3.dll")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE SHARED_LIBRARY FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/Release/glfw3.dll")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Mm][Ii][Nn][Ss][Ii][Zz][Ee][Rr][Ee][Ll])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE SHARED_LIBRARY FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/MinSizeRel/glfw3.dll")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ww][Ii][Tt][Hh][Dd][Ee][Bb][Ii][Nn][Ff][Oo])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE SHARED_LIBRARY FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/RelWithDebInfo/glfw3.dll")
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  if(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Dd][Ee][Bb][Uu][Gg])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE SHARED_LIBRARY FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/Debug/glew32.dll")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE SHARED_LIBRARY FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/Release/glew32.dll")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Mm][Ii][Nn][Ss][Ii][Zz][Ee][Rr][Ee][Ll])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE SHARED_LIBRARY FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/MinSizeRel/glew32.dll")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ww][Ii][Tt][Hh][Dd][Ee][Bb][Ii][Nn][Ff][Oo])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE SHARED_LIBRARY FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/RelWithDebInfo/glew32.dll")
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/resource/city_modular_v1/runtime" TYPE FILE FILES
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/bollard.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/bottle.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/building_0.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/building_1.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/cabinet.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/crate.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/flying_base_fly.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/flying_base_idle.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/flying_base_walk.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/humanoid_brown_attack.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/humanoid_brown_idle.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/humanoid_brown_walk.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/humanoid_gray_attack.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/humanoid_gray_idle.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/humanoid_gray_walk.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/kiosk.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/lamp.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/pavement.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/quadruped_base_idle.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/quadruped_base_walk.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/road.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/table.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/tree.rgba"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/city_modular_v1/runtime/washer.rgba"
    )
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/resource/fonts" TYPE FILE FILES
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/fonts/NotoSansKR.ttf"
    "C:/Users/C221-15/Documents/GitHub/Game_SE/resource/fonts/OFL.txt"
    )
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/." TYPE FILE FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/ThirdParty/THIRD_PARTY_NOTICES.txt")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/licenses" TYPE FILE RENAME "GLFW-LICENSE.md" FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/ThirdParty/glfw-3.4/LICENSE.md")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/licenses" TYPE FILE RENAME "GLEW-LICENSE.txt" FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/ThirdParty/glew-2.2.0/LICENSE.txt")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/licenses" TYPE FILE RENAME "stb-LICENSE.txt" FILES "C:/Users/C221-15/Documents/GitHub/Game_SE/ThirdParty/stb/LICENSE")
endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
if(CMAKE_INSTALL_LOCAL_ONLY)
  file(WRITE "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/install_local_manifest.txt"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
endif()
if(CMAKE_INSTALL_COMPONENT)
  if(CMAKE_INSTALL_COMPONENT MATCHES "^[a-zA-Z0-9_.+-]+$")
    set(CMAKE_INSTALL_MANIFEST "install_manifest_${CMAKE_INSTALL_COMPONENT}.txt")
  else()
    string(MD5 CMAKE_INST_COMP_HASH "${CMAKE_INSTALL_COMPONENT}")
    set(CMAKE_INSTALL_MANIFEST "install_manifest_${CMAKE_INST_COMP_HASH}.txt")
    unset(CMAKE_INST_COMP_HASH)
  endif()
else()
  set(CMAKE_INSTALL_MANIFEST "install_manifest.txt")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  file(WRITE "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/${CMAKE_INSTALL_MANIFEST}"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
endif()
