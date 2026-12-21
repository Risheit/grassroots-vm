cmake_minimum_required(VERSION 4.5.0)

project(
  GrassrootsVM
  VERSION 0.1.0
  LANGUAGES C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Set output directories
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

set(CACHE{EXT_TESTS} TYPE BOOL HELP "Enable C-Core testing framework" VALUE ON)

add_subdirectory(core)

add_subdirectory(gvm)
# add_subdirectory(gsm) # TODO: Build out GSM
