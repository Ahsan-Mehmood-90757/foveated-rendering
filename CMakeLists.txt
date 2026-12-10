cmake_minimum_required(VERSION 3.16)
project(foveated_rendering LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(FOV_BUILD_TESTS "Build unit tests" ON)
option(FOV_SANITIZE "Build with ASan+UBSan (GCC/Clang)" OFF)

function(fov_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
    if(FOV_SANITIZE)
      target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
  endif()
endfunction()

# Platform-independent foveation algorithm. Must never include DirectX headers.
add_library(fov_core STATIC
  src/core/ShadingRate.cpp
  src/core/FoveationMap.cpp
  src/core/RateSelection.cpp)
target_include_directories(fov_core PUBLIC src)
fov_warnings(fov_core)

# Debug visualisation (PNG writer + map renderer). Also platform independent.
add_library(fov_viz STATIC src/viz/MapImage.cpp)
target_link_libraries(fov_viz PUBLIC fov_core)
fov_warnings(fov_viz)

add_executable(foveation_viz tools/foveation_viz.cpp)
target_link_libraries(foveation_viz PRIVATE fov_viz)
fov_warnings(foveation_viz)

if(FOV_BUILD_TESTS)
  enable_testing()
  foreach(t FoveationMapTests RateSelectionTests MapImageTests)
    add_executable(${t} tests/${t}.cpp)
    target_include_directories(${t} PRIVATE tests)
    target_link_libraries(${t} PRIVATE fov_viz)
    fov_warnings(${t})
    add_test(NAME ${t} COMMAND ${t})
  endforeach()
endif()
