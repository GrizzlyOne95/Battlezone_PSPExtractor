# Battlezone PSP as a native program: PortableKit, this folder's profile and
# host code, and the code recompiled from your own disc. See README.md.
cmake_minimum_required(VERSION 3.20)
project(BattlezoneNative VERSION 0.1.0 LANGUAGES CXX)
get_filename_component(bz_build "${CMAKE_CURRENT_SOURCE_DIR}/../../build" ABSOLUTE)
set(PORTABLEKIT_DIR "${bz_build}/PortableKit" CACHE PATH "PortableKit checkout with patches/ applied")
set(BZ_CORPUS_DIR "${bz_build}/corpus" CACHE PATH "Directory holding generated/ (none yet: interpreter only)")
add_subdirectory("${PORTABLEKIT_DIR}" portablekit)
file(GLOB bz_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/host/*.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/game/*.cpp")
portablekit_add_game(BattlezoneNative PROFILE_DIR "${BZ_CORPUS_DIR}" SOURCES ${bz_sources})
target_include_directories(BattlezoneNative PRIVATE host game)
# Both sides of a network game must compute the same floats.
if(NOT MSVC)
    set_source_files_properties(${bz_sources} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
