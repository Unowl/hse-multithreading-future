cmake_minimum_required(VERSION 3.16)
project(hw6_thread_pool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

add_executable(test_value_future tests/test_value_future.cpp)
target_include_directories(test_value_future PRIVATE . tests)
add_test(NAME test_value_future COMMAND test_value_future)

add_executable(test_void_future tests/test_void_future.cpp)
target_include_directories(test_void_future PRIVATE . tests)
add_test(NAME test_void_future COMMAND test_void_future)

add_executable(test_exception_propagation tests/test_exception_propagation.cpp)
target_include_directories(test_exception_propagation PRIVATE . tests)
add_test(NAME test_exception_propagation COMMAND test_exception_propagation)

add_executable(test_many_tasks tests/test_many_tasks.cpp)
target_include_directories(test_many_tasks PRIVATE . tests)
add_test(NAME test_many_tasks COMMAND test_many_tasks)
