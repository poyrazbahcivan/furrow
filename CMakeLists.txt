cmake_minimum_required(VERSION 3.20)
project(furrow LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(FURROW_WERROR "Warnings as errors" ON)
set(FURROW_WARN -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion)

# Vendored Clipper2 (Boost licence)
file(GLOB CLIPPER_SRC third_party/clipper2/src/*.cpp)
add_library(clipper2 STATIC ${CLIPPER_SRC})
target_include_directories(clipper2 SYSTEM PUBLIC third_party/clipper2/include)

# Safety logic + protocol (C99, shared with the STM32 firmware)
add_library(furrow_safety STATIC core/safety/furrow_safety.c core/safety/furrow_protocol.c)
target_include_directories(furrow_safety PUBLIC core/safety)
target_compile_options(furrow_safety PRIVATE -Wall -Wextra -Wconversion $<$<BOOL:${FURROW_WERROR}>:-Werror>)

set(CORE_SRC core/src/geometry.cpp core/src/dubins.cpp core/src/path.cpp core/src/coverage.cpp
  core/src/ekf.cpp core/src/control.cpp core/src/geofence.cpp core/src/geodesy.cpp core/src/autopilot.cpp
  core/src/nmea.cpp core/src/mmwave.cpp core/src/mission.cpp core/src/rtcm.cpp)
add_library(furrow_core STATIC ${CORE_SRC})
target_include_directories(furrow_core PUBLIC core/include)
target_link_libraries(furrow_core PUBLIC clipper2 furrow_safety)
target_compile_options(furrow_core PRIVATE ${FURROW_WARN} $<$<BOOL:${FURROW_WERROR}>:-Werror>)

# Safety MCU firmware logic, compiled for the host (tests/test_safety_app.cpp).
add_library(furrow_safety_fw STATIC firmware/safety-stm32g0/src/safety_app.c firmware/remote/src/remote_app.c
  firmware/common/sx1262.c firmware/common/tilt.c)
target_include_directories(furrow_safety_fw PUBLIC firmware/safety-stm32g0/src firmware/remote/src firmware/common)
target_link_libraries(furrow_safety_fw PUBLIC furrow_safety)
target_compile_options(furrow_safety_fw PRIVATE -Wall -Wextra -Wno-unused-parameter $<$<BOOL:${FURROW_WERROR}>:-Werror>)

# Single-precision build of the estimator/controllers, as compiled for the ESP32-S3 FPU.
add_library(furrow_core_f32 STATIC core/src/ekf.cpp core/src/control.cpp core/src/path.cpp core/src/geometry.cpp core/src/geofence.cpp)
target_include_directories(furrow_core_f32 PUBLIC core/include)
target_compile_definitions(furrow_core_f32 PUBLIC FURROW_REAL_FLOAT)
target_link_libraries(furrow_core_f32 PUBLIC clipper2)
target_compile_options(furrow_core_f32 PRIVATE ${FURROW_WARN} -Wno-double-promotion -Wno-float-conversion $<$<BOOL:${FURROW_WERROR}>:-Werror>)

enable_testing()
file(GLOB TEST_SRC tests/test_*.cpp)
foreach(t ${TEST_SRC})
  get_filename_component(name ${t} NAME_WE)
  if(name STREQUAL "test_ekf_f32")
    add_executable(${name} ${t})
    target_link_libraries(${name} furrow_core_f32)
  elseif(name STREQUAL "test_safety_app")
    add_executable(${name} ${t})
    target_link_libraries(${name} furrow_safety_fw)
  else()
    add_executable(${name} ${t})
    target_link_libraries(${name} furrow_core)
  endif()
  target_include_directories(${name} PRIVATE tests)
  add_test(NAME ${name} COMMAND ${name})
endforeach()

if(EXISTS ${CMAKE_SOURCE_DIR}/sim/CMakeLists.txt)
  add_subdirectory(sim)
endif()
