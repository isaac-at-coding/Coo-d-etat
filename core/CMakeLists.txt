cmake_minimum_required(VERSION 3.14)
project(CooDEtatCoreModule LANGUAGES CXX)

if(DEFINED ENV{LOGOS_MODULE_BUILDER_ROOT})
    include($ENV{LOGOS_MODULE_BUILDER_ROOT}/cmake/LogosModule.cmake)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/LogosModule.cmake")
    include(cmake/LogosModule.cmake)
else()
    message(FATAL_ERROR "LogosModule.cmake not found. Set LOGOS_MODULE_BUILDER_ROOT or ensure logos-module-builder is in your flake inputs.")
endif()

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/metadata.json" METADATA_JSON)
string(JSON MODULE_NAME GET ${METADATA_JSON} name)

# gk/ is the game SDK, vendored by sdk/vendor.sh (keep it in sync; don't edit it here).
logos_module(
    NAME ${MODULE_NAME}
    SOURCES
        src/coo_d_etat_core_impl.h
        src/coo_d_etat_core_impl.cpp
        src/coo_d_etat.h
        src/coo_d_etat.cpp
        src/duel.h
        src/coo_d_etat_host.h
        src/coo_d_etat_host.cpp
        gk/game.h
        gk/record.h
        gk/record.cpp
        gk/pow.h
        gk/pow.cpp
        gk/check.h
        gk/check.cpp
        gk/beacon.h
        gk/beacon.cpp
        gk/claim.h
        gk/claim.cpp
        gk/session.h
        gk/session.cpp
        gk/host.h
        gk/host.cpp
        gk/score.h
        gk/score.cpp
        gk/board.h
        gk/board.cpp
        gk/delivery_scores.h
        gk/delivery_scores.cpp
        gk/delivery_health.h
        gk/delivery_node.h
        gk/delivery_node.cpp
        gk/delivery_transport.hpp
        gk/segment_compat.hpp
        gk/claimer.h
        gk/rln_claim.h
        gk/rln_claim.cpp
        mp/mp.h
        mp/mp.cpp
        mp/mp_delivery.h
        mp/mp_delivery.cpp
    INCLUDE_DIRS src gk mp
)

find_path(SODIUM_INCLUDE_DIR sodium.h REQUIRED)
find_library(SODIUM_LIBRARY NAMES sodium libsodium REQUIRED)
target_include_directories(${MODULE_NAME}_module_plugin PRIVATE ${SODIUM_INCLUDE_DIR})
target_link_libraries(${MODULE_NAME}_module_plugin PRIVATE ${SODIUM_LIBRARY})

find_package(CURL REQUIRED)
target_link_libraries(${MODULE_NAME}_module_plugin PRIVATE CURL::libcurl)

option(COO_SOLO "Restrict to AI matches" OFF)
if(COO_SOLO)
    target_compile_definitions(${MODULE_NAME}_module_plugin PRIVATE COO_SOLO)
endif()

# Views can't play sound in Basecamp, so the core does (macOS: AVFoundation, Linux and Windows: miniaudio).
if(APPLE)
    enable_language(OBJCXX)
    target_sources(${MODULE_NAME}_module_plugin PRIVATE src/sound.mm)
    target_link_libraries(${MODULE_NAME}_module_plugin PRIVATE "-framework AVFoundation" "-framework Foundation")
elseif(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(${MODULE_NAME}_module_plugin PRIVATE src/sound_linux.cpp)
    if(WIN32)
        target_compile_definitions(${MODULE_NAME}_module_plugin PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
        target_link_libraries(${MODULE_NAME}_module_plugin PRIVATE ole32 winmm uuid)
    else()
        target_link_libraries(${MODULE_NAME}_module_plugin PRIVATE ${CMAKE_DL_LIBS} m)
    endif()
else()
    target_sources(${MODULE_NAME}_module_plugin PRIVATE src/sound_none.cpp)
endif()
