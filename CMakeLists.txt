cmake_minimum_required(VERSION 3.25)
project(fabric-installer-native-bootstrap LANGUAGES CXX RC)

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The bootstrap requires an x64 or ARM64 build.")
endif()

file(GLOB_RECURSE bootstrap_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)

add_executable(${PROJECT_NAME} WIN32
    ${bootstrap_sources}
    fabric-installer-native-bootstrap.rc
    fabric-installer-native-bootstrap.manifest
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    MSVC_DEBUG_INFORMATION_FORMAT ProgramDatabase
    INTERPROCEDURAL_OPTIMIZATION_RELEASE ON
)

target_compile_definitions(${PROJECT_NAME} PRIVATE UNICODE _UNICODE)
target_compile_options(${PROJECT_NAME} PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:/W4;/WX;/sdl;/guard:cf>"
)
target_link_libraries(${PROJECT_NAME} PRIVATE comctl32 userenv)
target_link_options(${PROJECT_NAME} PRIVATE
    /DEBUG
    /DEPENDENTLOADFLAG:0x800
    /guard:cf
    "$<$<CONFIG:Release>:/OPT:REF,ICF>"
)

if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    target_link_options(${PROJECT_NAME} PRIVATE "$<$<CONFIG:Release>:/CETCOMPAT>")
endif()
