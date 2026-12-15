cmake_minimum_required(VERSION 3.16)
project(hello_systemc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(VCML_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../vcml" CACHE PATH "Path to VCML source")
set(VCML_CMAKE_DIR "${VCML_SRC_DIR}/cmake" CACHE PATH "Path to VCML CMake modules")
set(MWR_HOME "${VCML_SRC_DIR}/build/mwr-src" CACHE PATH "Path to MWR source")
set(SYSTEMC_HOME "${VCML_SRC_DIR}/build/systemc-src" CACHE PATH "Path to VCML-compatible SystemC source")

list(APPEND CMAKE_MODULE_PATH "${VCML_CMAKE_DIR}")
include(FindGithubRepo)
find_package(vcml CONFIG REQUIRED HINTS /usr/local/lib/cmake /opt/vcml/lib/cmake)

add_executable(hello_systemc src/main.cpp)
target_link_libraries(hello_systemc PRIVATE SystemC::systemc m)

add_executable(aritmetic_s src/aritmetic_mod.cpp)
target_link_libraries(aritmetic_s PRIVATE SystemC::systemc m)

add_executable(timer_s src/timer_mod.cpp)
target_link_libraries(timer_s PRIVATE SystemC::systemc m)

add_executable(adc_s src/adc_mod.cpp)
target_link_libraries(adc_s PRIVATE SystemC::systemc m)

add_executable(pwm_generator src/pwm_generator.cpp)
target_link_libraries(pwm_generator PRIVATE SystemC::systemc m)

add_executable(pwm_vcml src/pwm_gen_vcml.cpp)
target_link_libraries(pwm_vcml PRIVATE vcml)
