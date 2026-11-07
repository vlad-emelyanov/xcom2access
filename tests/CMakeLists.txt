# Graph kernel conformance suite. Compiles src/Graph/** STANDALONE — no game SDK, Prism, or
# Windows include paths or links — which is what enforces the kernel/host boundary (spec §0).
#
# src/wire_record.cpp is the one SOURCE here that does not live under src/Graph/. It is a sibling
# of the kernel rather than part of it — the companion's wire grammar — and it is compiled by this
# target for the same reason the kernel is: it is STL-only on purpose, and being built with no
# engine header on the include path is what proves it. Its own rule (an empty VALUE is kept, so a
# repeating field stays positional) was pinned by nothing while the parse still lived inside
# menu_navigator.cpp, which includes windows.h and cannot be compiled here.
add_executable(GraphTests
    graph/TestHarness.hpp
    graph/TestMain.cpp
    graph/GraphBuilderTests.cpp
    graph/KeyGraphTests.cpp
    graph/GraphAnnouncerTests.cpp
    graph/FlyoutTests.cpp
    graph/GraphSheetTests.cpp
    graph/WireRecordTests.cpp
    graph/FlyoverMatchTests.cpp
    graph/SpeechNormaliseTests.cpp
    graph/DetailStepsTests.cpp
    graph/AimChainTests.cpp
    graph/SpeechPacerTests.cpp
    graph/SpeechBackendPolicyTests.cpp
    graph/RoomReadyTests.cpp
    ${CMAKE_SOURCE_DIR}/src/Graph/GraphBuilder.cpp
    ${CMAKE_SOURCE_DIR}/src/Graph/GraphSheet.cpp
    ${CMAKE_SOURCE_DIR}/src/Graph/KeyGraph.cpp
    ${CMAKE_SOURCE_DIR}/src/Graph/GraphAnnouncer.cpp
    ${CMAKE_SOURCE_DIR}/src/wire_record.cpp
    ${CMAKE_SOURCE_DIR}/src/flyover_match.cpp
    ${CMAKE_SOURCE_DIR}/src/speech_normalise.cpp
    ${CMAKE_SOURCE_DIR}/src/detail_steps.cpp
    ${CMAKE_SOURCE_DIR}/src/speech_pacer.cpp
)

target_include_directories(GraphTests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/graph
)

# SpeechNormaliseTests.cpp holds Cyrillic literals; MSVC reads source as the ANSI page without this.
if(MSVC)
    target_compile_options(GraphTests PRIVATE /utf-8)
endif()

add_test(NAME GraphTests COMMAND GraphTests)

# The other half of the kernel/host boundary. The target above proves the kernel needs no SDK,
# but the Windows SDK sits on MSVC's DEFAULT include path, so it would happily compile an
# `#include <windows.h>` — the contract's Windows clause had no teeth at all. This script reads
# the includes instead of compiling them; it needs no game, no SDK and no compiler.
add_test(NAME GraphKernelBoundary
    COMMAND ${CMAKE_COMMAND}
        -DKERNEL_DIR=${CMAKE_SOURCE_DIR}/src/Graph
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckKernelIncludes.cmake)
