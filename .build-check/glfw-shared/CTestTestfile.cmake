# CMake generated Testfile for 
# Source directory: C:/Users/C221-15/Documents/GitHub/Game_SE
# Build directory: C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
if(CTEST_CONFIGURATION_TYPE MATCHES "^([Dd][Ee][Bb][Uu][Gg])$")
  add_test([=[portable_korean_font]=] "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/Debug/PortableFontChecks.exe")
  set_tests_properties([=[portable_korean_font]=] PROPERTIES  WORKING_DIRECTORY "C:/Users/C221-15/Documents/GitHub/Game_SE" _BACKTRACE_TRIPLES "C:/Users/C221-15/Documents/GitHub/Game_SE/CMakeLists.txt;105;add_test;C:/Users/C221-15/Documents/GitHub/Game_SE/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
  add_test([=[portable_korean_font]=] "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/Release/PortableFontChecks.exe")
  set_tests_properties([=[portable_korean_font]=] PROPERTIES  WORKING_DIRECTORY "C:/Users/C221-15/Documents/GitHub/Game_SE" _BACKTRACE_TRIPLES "C:/Users/C221-15/Documents/GitHub/Game_SE/CMakeLists.txt;105;add_test;C:/Users/C221-15/Documents/GitHub/Game_SE/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Mm][Ii][Nn][Ss][Ii][Zz][Ee][Rr][Ee][Ll])$")
  add_test([=[portable_korean_font]=] "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/MinSizeRel/PortableFontChecks.exe")
  set_tests_properties([=[portable_korean_font]=] PROPERTIES  WORKING_DIRECTORY "C:/Users/C221-15/Documents/GitHub/Game_SE" _BACKTRACE_TRIPLES "C:/Users/C221-15/Documents/GitHub/Game_SE/CMakeLists.txt;105;add_test;C:/Users/C221-15/Documents/GitHub/Game_SE/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Rr][Ee][Ll][Ww][Ii][Tt][Hh][Dd][Ee][Bb][Ii][Nn][Ff][Oo])$")
  add_test([=[portable_korean_font]=] "C:/Users/C221-15/Documents/GitHub/Game_SE/.build-check/glfw-shared/bin/RelWithDebInfo/PortableFontChecks.exe")
  set_tests_properties([=[portable_korean_font]=] PROPERTIES  WORKING_DIRECTORY "C:/Users/C221-15/Documents/GitHub/Game_SE" _BACKTRACE_TRIPLES "C:/Users/C221-15/Documents/GitHub/Game_SE/CMakeLists.txt;105;add_test;C:/Users/C221-15/Documents/GitHub/Game_SE/CMakeLists.txt;0;")
else()
  add_test([=[portable_korean_font]=] NOT_AVAILABLE)
endif()
subdirs("ThirdParty/glfw-3.4")
