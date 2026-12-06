cmake_minimum_required(VERSION 3.16)
project(OnlineLearningLab3 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(learning STATIC people.cpp catalog.cpp assessment.cpp progress.cpp community.cpp)
target_compile_features(learning PUBLIC cxx_std_17)

add_executable(learning_demo main.cpp)
target_link_libraries(learning_demo PRIVATE learning)

enable_testing()
add_executable(learning_tests tests.cpp)
target_link_libraries(learning_tests PRIVATE learning)
add_test(NAME learning_tests COMMAND learning_tests)
