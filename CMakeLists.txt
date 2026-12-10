cmake_minimum_required(VERSION 3.25)
project(fabric-installer-native-bootstrap LANGUAGES CXX RC)

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The bootstrap requires an x64 or ARM64 build.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT ProgramDatabase)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_compile_definitions(UNICODE _UNICODE)
add_compile_options(
    "$<$<COMPILE_LANGUAGE:CXX>:/W4;/WX;/sdl;/guard:cf>"
)
add_link_options(
    /DEBUG
    /DEPENDENTLOADFLAG:0x800
    /guard:cf
    "$<$<CONFIG:Release>:/OPT:REF,ICF>"
)

if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    add_link_options("$<$<CONFIG:Release>:/CETCOMPAT>")
endif()

file(GLOB_RECURSE bootstrap_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM bootstrap_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")

add_library(bootstrap-core STATIC ${bootstrap_sources})
target_include_directories(bootstrap-core PUBLIC src)
target_link_libraries(bootstrap-core PRIVATE comctl32 userenv winhttp)

add_executable(${PROJECT_NAME} WIN32
    src/main.cpp
    fabric-installer-native-bootstrap.rc
    fabric-installer-native-bootstrap.manifest
)
target_link_libraries(${PROJECT_NAME} PRIVATE bootstrap-core)

enable_testing()
add_subdirectory(test)
