cmake_minimum_required(VERSION 3.20)

project(DispatcherProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Boost REQUIRED COMPONENTS process system)

add_executable(dispatcher main.cpp)
target_include_directories(dispatcher PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(dispatcher PRIVATE Boost::process Boost::system)
target_compile_definitions(dispatcher PRIVATE BOOST_ERROR_CODE_HEADER_ONLY)

add_executable(dispatcher_tests test.cpp)
target_include_directories(dispatcher_tests PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(dispatcher_tests PRIVATE Boost::process Boost::system)
target_compile_definitions(dispatcher_tests PRIVATE BOOST_ERROR_CODE_HEADER_ONLY)

enable_testing()
add_test(NAME dispatcher_tests COMMAND dispatcher_tests)
