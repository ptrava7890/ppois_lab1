cmake_minimum_required(VERSION 3.16)
project(PharmaLab2 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(pharma STATIC
    catalog.cpp
    stock.cpp
    delivery.cpp
    sales.cpp
    pharma.cpp
)
target_compile_features(pharma PUBLIC cxx_std_20)
target_include_directories(pharma PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(pharma_demo main.cpp)
target_link_libraries(pharma_demo PRIVATE pharma)

enable_testing()
add_executable(pharma_tests tests.cpp)
target_link_libraries(pharma_tests PRIVATE pharma)
add_test(NAME pharma_tests COMMAND pharma_tests)
