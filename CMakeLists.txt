cmake_minimum_required(VERSION 3.10)
project(ModernMem VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

if(MSVC)
    add_compile_options(/W4 /WX- /wd4514)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build" FORCE)
endif()

set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo" "MinSizeRel" "MiniSIzeRel")


option(BUILD_TESTS "Build tests" ON)
option(BUILD_EXAMPLES "Build examples" ON)


add_subdirectory(src)
add_executable(main ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp)
target_link_libraries(main PRIVATE core)
target_link_directories(main PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(BUILD_TESTS)
    add_subdirectory(test)
endif()

