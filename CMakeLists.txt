cmake_minimum_required(VERSION 3.23)

project(samet LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)

set(VALID_BUILD_TYPES "Debug" "Release" "RelWithDebInfo" "MinSizeRel")

#Set the default build type if this is the first time cmake is run and nothing has been set
if (NOT EXISTS ${CMAKE_BINARY_DIR}/CMakeCache.txt)
  if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build, options are: Debug Release RelWithDebInfo MinSizeRel." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS ${VALID_BUILD_TYPES})
  endif()
endif()

list(FIND VALID_BUILD_TYPES "${CMAKE_BUILD_TYPE}" _build_type_index)
if(_build_type_index EQUAL -1)
  message(FATAL_ERROR "Invalid build type: ${CMAKE_BUILD_TYPE}. Valid options are: ${VALID_BUILD_TYPES}")
endif()

include(CTest)


add_subdirectory(src)
if(BUILD_TESTING)
add_subdirectory(test)
endif()