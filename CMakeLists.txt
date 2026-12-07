cmake_minimum_required(VERSION 3.21)
project(krabi_gui)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(builtin_interfaces REQUIRED)
find_package(diagnostic_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(krabi_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)
find_package(tf2 REQUIRED)
find_package(tf2_geometry_msgs REQUIRED)
find_package(tf2_ros REQUIRED)

# Slint C++ SDK (https://github.com/slint-ui/slint/releases: Slint-cpp-*-Linux-*.tar.gz).
# Unpack it anywhere and give its folder with -DCMAKE_PREFIX_PATH=... or SLINT_PREFIX=...
# If the slint-compiler of the same release sits at its root, it is used; otherwise CMake
# downloads it.
if(DEFINED ENV{SLINT_PREFIX})
  list(APPEND CMAKE_PREFIX_PATH "$ENV{SLINT_PREFIX}")
endif()
if(NOT SLINT_COMPILER)
  foreach(prefix IN LISTS CMAKE_PREFIX_PATH)
    if(EXISTS "${prefix}/slint-compiler")
      set(SLINT_COMPILER "${prefix}/slint-compiler" CACHE STRING "Path to the slint-compiler executable")
    endif()
  endforeach()
endif()
find_package(Slint REQUIRED)

# ── No UI, no ROS: the rules of the GUI, tested alone ────────────────────────
add_library(krabi_gui_core STATIC
  src/banner.cpp
  src/diagnostics.cpp
  src/geometry.cpp
  src/pre_match.cpp
  src/system.cpp)
target_include_directories(krabi_gui_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

# ── The ROS node of the GUI (no Slint), tested with a fake simulator ────────
add_library(krabi_gui_ros STATIC src/ros_node.cpp)
target_link_libraries(krabi_gui_ros PUBLIC krabi_gui_core)
ament_target_dependencies(krabi_gui_ros PUBLIC
  rclcpp builtin_interfaces diagnostic_msgs geometry_msgs krabi_msgs sensor_msgs std_msgs
  std_srvs tf2 tf2_geometry_msgs tf2_ros)

# ── The GUI ──────────────────────────────────────────────────────────────────
add_executable(krabi_gui
  src/app.cpp
  src/camera.cpp
  src/main.cpp)
target_link_libraries(krabi_gui krabi_gui_ros krabi_gui_core Slint::Slint)
target_include_directories(krabi_gui PRIVATE src)
ament_target_dependencies(krabi_gui
  rclcpp builtin_interfaces diagnostic_msgs geometry_msgs krabi_msgs sensor_msgs std_msgs
  std_srvs tf2 tf2_geometry_msgs tf2_ros)
# Images are embedded in the executable: nothing to install beside it
slint_target_sources(krabi_gui ui/main.slint)

install(TARGETS krabi_gui DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  foreach(name banner pre_match diagnostics geometry)
    ament_add_gtest(test_${name} test/test_${name}.cpp)
    target_link_libraries(test_${name} krabi_gui_core)
  endforeach()

  find_package(rosgraph_msgs REQUIRED)
  find_package(tf2_msgs REQUIRED)
  ament_add_gtest(test_ros_node test/test_ros_node.cpp)
  target_link_libraries(test_ros_node krabi_gui_ros)
  ament_target_dependencies(test_ros_node rosgraph_msgs tf2_msgs)
endif()

ament_package()
