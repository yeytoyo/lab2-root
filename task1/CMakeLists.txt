add_library(compositor_core STATIC
    analysis.cpp application.cpp canvas.cpp compositor.cpp locking.cpp
    options.cpp ppm.cpp rect_io.cpp renderer.cpp)
target_include_directories(compositor_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(compositor_core PUBLIC Threads::Threads)

add_executable(compositor main.cpp)
target_link_libraries(compositor PRIVATE compositor_core)

add_executable(compositor_tests tests/tests.cpp)
target_include_directories(compositor_tests PRIVATE ${PROJECT_SOURCE_DIR}/common)
target_link_libraries(compositor_tests PRIVATE compositor_core)
add_test(NAME compositor_tests COMMAND compositor_tests)
