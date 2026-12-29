cmake_minimum_required(VERSION 3.16)
project(hexapod_voxel CXX)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
# Strict ISO C++20: no GNU extensions, so the code stays portable across
# compilers (-std=c++20 rather than -std=gnu++20).
set(CMAKE_CXX_EXTENSIONS OFF)

# --- Static analysis --------------------------------------------------------
# clang-tidy runs as part of the compilation, never as a git hook: a check that
# needs the full include path belongs where the include path exists. Disable it
# with -DHEXAPOD_ENABLE_CLANG_TIDY=OFF for a quick build.
option(HEXAPOD_ENABLE_CLANG_TIDY "Run clang-tidy while compiling" ON)
if(HEXAPOD_ENABLE_CLANG_TIDY)
  find_program(CLANG_TIDY_EXE NAMES clang-tidy)
  if(CLANG_TIDY_EXE)
    set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXE}")
  else()
    message(STATUS "clang-tidy not found: static analysis is disabled")
  endif()
endif()

# One compile_commands.json per package; scripts/merge-compile-commands.sh joins
# them into a single file at the root of the workspace for clangd.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Everything here is geometry in the standard library: no ROS, no Godot, no GPU.
# It is an ament package only so that colcon builds and tests it with the rest;
# without ament, on the workstation for one, the same file is a plain CMake
# project. See doc/voxel.md.
find_package(ament_cmake QUIET)

add_library(
  voxel_core STATIC
  src/carve.cc
  src/cleanup.cc
  src/density.cc
  src/exterior.cc
  src/full_pass.cc
  src/glb.cc
  src/grid.cc
  src/mesh.cc
  src/morphology.cc
  src/splat_ply.cc)
target_include_directories(voxel_core PUBLIC include)

# The program without its main(), so that the tests can call it.
add_library(voxelise_program STATIC src/command_line.cc)
target_link_libraries(voxelise_program PUBLIC voxel_core)

add_executable(hexapod_voxelise src/main.cc)
target_link_libraries(hexapod_voxelise PRIVATE voxelise_program)

set(VOXEL_TESTS
    test/scene.cpp
    test/test_carve.cpp
    test/test_cleanup.cpp
    test/test_density.cpp
    test/test_full_pass.cpp
    test/test_grid.cpp
    test/test_mesh.cpp
    test/test_splat_ply.cpp)

# nlohmann-json, of vcpkg.json, is for the tests alone: they read the .glb back.
if(ament_cmake_FOUND)
  install(TARGETS hexapod_voxelise DESTINATION lib/${PROJECT_NAME})

  if(BUILD_TESTING)
    find_package(ament_cmake_gtest REQUIRED)
    find_package(nlohmann_json REQUIRED)
    ament_add_gtest(test_voxel ${VOXEL_TESTS})
    if(TARGET test_voxel)
      target_link_libraries(test_voxel voxelise_program
                            nlohmann_json::nlohmann_json)
    endif()
  endif()

  ament_package()
else()
  include(CTest)
  if(BUILD_TESTING)
    find_package(GTest QUIET)
    find_package(nlohmann_json QUIET)
    if(GTest_FOUND AND nlohmann_json_FOUND)
      add_executable(test_voxel ${VOXEL_TESTS})
      target_link_libraries(test_voxel voxelise_program GTest::gtest_main
                            nlohmann_json::nlohmann_json)
      add_test(NAME test_voxel COMMAND test_voxel)
    else()
      message(WARNING "GTest or nlohmann_json not found: the tests of "
                      "hexapod_voxel are not built")
    endif()
  endif()
endif()
