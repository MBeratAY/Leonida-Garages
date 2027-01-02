cmake_minimum_required(VERSION 3.24)
project(LeonidaGarages LANGUAGES CXX)

find_package(VISE 0.1 CONFIG REQUIRED)

add_library(Garaj28Unlock MODULE plugin.cpp)
target_link_libraries(Garaj28Unlock PRIVATE vise::sdk_cpp)
target_compile_features(Garaj28Unlock PRIVATE cxx_std_20)

set_target_properties(Garaj28Unlock PROPERTIES
    PREFIX ""
    SUFFIX ".asi"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
)
