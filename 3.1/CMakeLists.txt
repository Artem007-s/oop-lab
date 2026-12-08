cmake_minimum_required(VERSION 3.16)
project(RepairService LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Boost REQUIRED COMPONENTS json)
find_package(Threads REQUIRED)

add_executable(server
        main.cpp
)

target_include_directories(server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(server PRIVATE Boost::json Threads::Threads)

add_executable(tests
        tests.cpp
)

target_include_directories(tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tests PRIVATE Boost::json)

add_custom_target(run_tests
        COMMAND tests
        DEPENDS tests
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)