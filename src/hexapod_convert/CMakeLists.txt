cmake_minimum_required(VERSION 3.16)
project(hexapod_convert)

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

find_package(ament_cmake REQUIRED)
# All four are in vcpkg.json; on a host without vcpkg the system packages answer
# instead. None is fetched: every one of them is packaged.
find_package(Eigen3 REQUIRED NO_MODULE)
find_package(nlohmann_json REQUIRED)
find_package(pugixml REQUIRED)
find_package(assimp REQUIRED)

# The conversions are plain geometry and text with no ROS in them, so the tests
# run them on meshes and models made up in the test itself.
add_library(convert_core STATIC
            src/mass_model.cc src/mass_properties.cc src/mesh.cc
            src/mesh_loader.cc src/package_paths.cc src/urdf_document.cc
            src/usd_export.cc src/usda_text.cc)
target_include_directories(convert_core PUBLIC include)
target_link_libraries(convert_core PUBLIC Eigen3::Eigen
                      PRIVATE assimp::assimp nlohmann_json::nlohmann_json
                              pugixml::pugixml)

add_executable(${PROJECT_NAME} src/main.cc)
target_link_libraries(${PROJECT_NAME} PRIVATE convert_core)

install(TARGETS ${PROJECT_NAME} DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_convert test/test_mass_properties.cpp test/test_mesh.cpp
                  test/test_urdf_document.cpp test/test_mass_model.cpp
                  test/test_usda_text.cpp test/test_usd_export.cpp)
  if(TARGET test_convert)
    target_link_libraries(test_convert convert_core)
  endif()
endif()

ament_package()
