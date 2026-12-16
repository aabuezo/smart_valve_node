# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "/home/aabuezo/.espressif/v6.1.1/esp-idf/components/bootloader/subproject")
  file(MAKE_DIRECTORY "/home/aabuezo/.espressif/v6.1.1/esp-idf/components/bootloader/subproject")
endif()
file(MAKE_DIRECTORY
  "/home/aabuezo/code/esp32/smart_valve_node/build/bootloader"
  "/home/aabuezo/code/esp32/smart_valve_node/build/bootloader-prefix"
  "/home/aabuezo/code/esp32/smart_valve_node/build/bootloader-prefix/tmp"
  "/home/aabuezo/code/esp32/smart_valve_node/build/bootloader-prefix/src/bootloader-stamp"
  "/home/aabuezo/code/esp32/smart_valve_node/build/bootloader-prefix/src"
  "/home/aabuezo/code/esp32/smart_valve_node/build/bootloader-prefix/src/bootloader-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/aabuezo/code/esp32/smart_valve_node/build/bootloader-prefix/src/bootloader-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/aabuezo/code/esp32/smart_valve_node/build/bootloader-prefix/src/bootloader-stamp${cfgdir}") # cfgdir has leading slash
endif()
