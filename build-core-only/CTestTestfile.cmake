# CMake generated Testfile for 
# Source directory: C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM
# Build directory: C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/build-core-only
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
if(CTEST_CONFIGURATION_TYPE MATCHES "^([Dd][Ee][Bb][Uu][Gg])$")
  add_test("AcnaIdmTests" "C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/build-core-only/Debug/AcnaIdmTests.exe")
  set_tests_properties("AcnaIdmTests" PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/CMakeLists.txt;104;add_test;C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
  add_test("AcnaIdmTests" "C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/build-core-only/Release/AcnaIdmTests.exe")
  set_tests_properties("AcnaIdmTests" PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/CMakeLists.txt;104;add_test;C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Mm][Ii][Nn][Ss][Ii][Zz][Ee][Rr][Ee][Ll])$")
  add_test("AcnaIdmTests" "C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/build-core-only/MinSizeRel/AcnaIdmTests.exe")
  set_tests_properties("AcnaIdmTests" PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/CMakeLists.txt;104;add_test;C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Rr][Ee][Ll][Ww][Ii][Tt][Hh][Dd][Ee][Bb][Ii][Nn][Ff][Oo])$")
  add_test("AcnaIdmTests" "C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/build-core-only/RelWithDebInfo/AcnaIdmTests.exe")
  set_tests_properties("AcnaIdmTests" PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/CMakeLists.txt;104;add_test;C:/Users/Arnold Chinaka/Documents/VST DEV/ACNA IDM/CMakeLists.txt;0;")
else()
  add_test("AcnaIdmTests" NOT_AVAILABLE)
endif()
