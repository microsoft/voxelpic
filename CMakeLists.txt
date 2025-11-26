# Copyright (c) Microsoft Corporation.
# Licensed under the MIT License.

cmake_minimum_required(VERSION 3.15)

include(FetchContent)

file( STRINGS "VERSION" VOXELPIC_VERSION_FILE )

string( REPLACE "." ";" VOXELPIC_VERSION_LIST ${VOXELPIC_VERSION_FILE} )

list( GET VOXELPIC_VERSION_LIST 0 VOXELPIC_VERSION_MAJOR )

list( GET VOXELPIC_VERSION_LIST 1 VOXELPIC_VERSION_MINOR )

list( GET VOXELPIC_VERSION_LIST 2 VOXELPIC_VERSION_REVISION )

set( VOXELPIC_VERSION ${VOXELPIC_VERSION_MAJOR}.${VOXELPIC_VERSION_MINOR}.${VOXELPIC_VERSION_REVISION} )

message("Configure VOXELPIC_VERSION at ${VOXELPIC_VERSION}")

project( voxelpic VERSION ${VOXELPIC_VERSION} LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Fetch zlib first ---
FetchContent_Declare(
    zlib
    URL https://zlib.net/zlib-1.3.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP ON
)
FetchContent_MakeAvailable(zlib)

# --- Fetch libpng ---
FetchContent_Declare(
    libpng
    URL https://github.com/pnggroup/libpng/archive/refs/tags/v1.6.51.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP ON
)

# Pass zlib location to libpng before making it available
set(ZLIB_INCLUDE_DIR "${zlib_SOURCE_DIR}" CACHE INTERNAL "")
set(ZLIB_LIBRARY zlibstatic CACHE INTERNAL "") # or zlib for shared

FetchContent_MakeAvailable(libpng)

find_program(CLANG_FORMAT NAMES clang-format-18 )

string(COMPARE EQUAL ${CLANG_FORMAT} "CLANG_FORMAT-NOTFOUND" CLANG_FORMAT_NOT_FOUND)
if(CLANG_FORMAT_NOT_FOUND)
  message("voxelpic_format target not defined: no clang-format tool found")
else()
  file(GLOB_RECURSE ALL_SOURCE_FILES CONFIGURE_DEPENDS
        src/*.c
        src/*.h
        include/voxelpic/*.h
  )

  add_custom_target(voxelpic_format
                    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    COMMAND ${CLANG_FORMAT}
                    -i
                    ${ALL_SOURCE_FILES})
endif()

add_subdirectory(src)

set(INSTALL_CONFIGDIR cmake)
set(INSTALL_LIBDIR lib)
set(INSTALL_INCLUDEDIR include)
set(VOXELPIC_INSTALL_TARGETS voxelpic png_static)

install(TARGETS ${VOXELPIC_INSTALL_TARGETS}
  EXPORT ${PROJECT_NAME}_Targets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Create a ConfigVersion.cmake file
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
  ${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY AnyNewerVersion
)

configure_package_config_file(${PROJECT_SOURCE_DIR}/cmake/${PROJECT_NAME}Config.cmake.in
  ${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
  INSTALL_DESTINATION
  ${CMAKE_INSTALL_DATAROOTDIR}/${PROJECT_NAME}/cmake
)

install(EXPORT ${PROJECT_NAME}_Targets
  FILE ${PROJECT_NAME}Targets.cmake
  NAMESPACE ${PROJECT_NAME}::
  DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/${PROJECT_NAME}/cmake)

install(FILES ${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
  ${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/${PROJECT_NAME}/cmake)

export(EXPORT ${PROJECT_NAME}_Targets
  FILE ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Targets.cmake
  NAMESPACE ${PROJECT_NAME}::)

export(PACKAGE ${PROJECT_NAME})

install(DIRECTORY include/ DESTINATION ${INSTALL_INCLUDEDIR})
install(FILES 
  ${CMAKE_CURRENT_BINARY_DIR}/src/version.h  
  DESTINATION ${INSTALL_INCLUDEDIR}/voxelpic
)