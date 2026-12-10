file(GLOB test_sources CONFIGURE_DEPENDS "*.cpp")

foreach(test_source IN LISTS test_sources)
    get_filename_component(test_name "${test_source}" NAME_WLE)
    add_executable(${test_name} EXCLUDE_FROM_ALL "${test_source}")
    target_link_libraries(${test_name} PRIVATE bootstrap-core)
    add_test(NAME ${test_name} COMMAND ${test_name})
    list(APPEND test_targets ${test_name})
endforeach()

add_custom_target(run-tests
    COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${CMAKE_BINARY_DIR}" -C "$<CONFIG>" --verbose --no-tests=error
    DEPENDS ${test_targets}
    VERBATIM
)
