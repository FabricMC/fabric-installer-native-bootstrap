cmake_minimum_required(VERSION 3.25)
project(fabric-installer-native-bootstrap LANGUAGES C CXX RC)

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The bootstrap requires an x64 or ARM64 build.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT ProgramDatabase)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_compile_definitions(UNICODE _UNICODE NOMINMAX)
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

include(FetchContent)
FetchContent_Declare(seven_zip
    URL https://codeload.github.com/ip7z/7zip/zip/refs/tags/26.06
    URL_HASH SHA256=7feecb6526261d2929263b5c0d1ccfc6306d322ed2dda02809fc97d27236a343
    TLS_VERIFY TRUE
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(seven_zip)

# The ANSI-C decoder from C/Util/7z, excluding the CLI and optional assembly.
set(seven_zip_sources
    7zAlloc.c 7zArcIn.c 7zBuf.c 7zBuf2.c 7zCrc.c 7zCrcOpt.c 7zDec.c 7zFile.c 7zStream.c
    Bcj2.c Bra.c Bra86.c BraIA64.c CpuArch.c Delta.c Lzma2Dec.c LzmaDec.c
)
list(TRANSFORM seven_zip_sources PREPEND "${seven_zip_SOURCE_DIR}/C/")
add_library(seven-zip STATIC ${seven_zip_sources})
target_include_directories(seven-zip SYSTEM PUBLIC "${seven_zip_SOURCE_DIR}/C")
target_compile_definitions(seven-zip PRIVATE Z7_EXTRACT_ONLY)
target_compile_options(seven-zip PRIVATE /sdl /guard:cf)

file(GLOB_RECURSE bootstrap_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM bootstrap_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")

add_library(bootstrap-core STATIC ${bootstrap_sources})
target_include_directories(bootstrap-core PUBLIC src)
target_link_libraries(bootstrap-core PRIVATE seven-zip bcrypt comctl32 userenv winhttp)

add_executable(${PROJECT_NAME} WIN32
    src/main.cpp
    fabric-installer-native-bootstrap.rc
    fabric-installer-native-bootstrap.manifest
)
target_link_libraries(${PROJECT_NAME} PRIVATE bootstrap-core)

enable_testing()
add_subdirectory(test)
