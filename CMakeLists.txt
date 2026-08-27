cmake_minimum_required(VERSION 4.0)
project(LimitOrderBook)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

#core orderbook library
add_library(order_book src/order_book.cpp)
target_include_directories(order_book PUBLIC include)

#main executable
add_executable(LimitOrderBook main.cpp)
target_link_libraries(LimitOrderBook PRIVATE order_book)

#googletest
find_package(GTest REQUIRED)
enable_testing()
add_executable(order_book_tests tests/order_book_tests.cpp)
target_link_libraries(order_book_tests PRIVATE order_book GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(order_book_tests)

#benchmark
add_executable(order_book_benchmark benchmark/benchmark.cpp)
target_link_libraries(order_book_benchmark PRIVATE order_book)

#mixed_benchmark
add_executable(order_book_mixed_benchmark benchmark/mixed_benchmark.cpp)
target_link_libraries(order_book_mixed_benchmark PRIVATE order_book)

#profile_benchmark
add_executable(order_book_profile benchmark/profile_benchmark.cpp)
target_link_libraries(order_book_profile PRIVATE order_book)