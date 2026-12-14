find_package(Boost 1.80 REQUIRED)
# В Boost >= 1.89 Boost.Process — компонент с собственной библиотекой; в более старых он header-only.
find_package(Boost QUIET COMPONENTS process)

add_library(dispatcher_core STATIC
    application.cpp async_runner.cpp child_mode.cpp command.cpp
    options.cpp process_support.cpp report.cpp sync_runner.cpp text_encoding.cpp)
target_include_directories(dispatcher_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(dispatcher_core PUBLIC Boost::headers Threads::Threads)
if(TARGET Boost::process)
    target_link_libraries(dispatcher_core PUBLIC Boost::process)
endif()
if(WIN32)
    target_compile_definitions(dispatcher_core PUBLIC _WIN32_WINNT=0x0A00 NOMINMAX)
    target_link_libraries(dispatcher_core PUBLIC ws2_32 mswsock shell32)
endif()

add_executable(dispatcher main.cpp)
target_link_libraries(dispatcher PRIVATE dispatcher_core)

add_executable(dispatcher_tests tests/tests.cpp)
target_include_directories(dispatcher_tests PRIVATE ${PROJECT_SOURCE_DIR}/common)
target_link_libraries(dispatcher_tests PRIVATE dispatcher_core)
target_compile_definitions(dispatcher_tests PRIVATE DISPATCHER_BINARY="$<TARGET_FILE:dispatcher>")
add_dependencies(dispatcher_tests dispatcher)
add_test(NAME dispatcher_tests COMMAND dispatcher_tests)
