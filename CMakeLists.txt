# realm, a keep held against raids, an application for WeaverOS (README.md says how it is built and put in).
#
#   cmake -S . -B build -DWEAVEROS_DIR=<a clone of WeaverOS> -DPARTS_DIR=<a clone of the shared parts>
#   cmake --build build --config Release --target realm --parallel
cmake_minimum_required(VERSION 4.2) # as WeaverOS wants it
project(realm VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(WEAVEROS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../WeaverOS" CACHE PATH "A clone of WeaverOS: this is built for the session of that version")
if(NOT EXISTS "${WEAVEROS_DIR}/cmake/LivingPiece.cmake")
  message(FATAL_ERROR "There is no WeaverOS at ${WEAVEROS_DIR}. Clone it there, or say where it is: -DWEAVEROS_DIR=<folder>")
endif()
set(PARTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../parts" CACHE PATH "A clone of the shared parts, the libraries this stands on")
if(NOT EXISTS "${PARTS_DIR}/timeline/timeline.hpp")
  message(FATAL_ERROR "There are no shared parts at ${PARTS_DIR}. Clone them there, or say where they are: -DPARTS_DIR=<folder>")
endif()
add_subdirectory("${WEAVEROS_DIR}" weaveros EXCLUDE_FROM_ALL)
add_subdirectory("${PARTS_DIR}" parts EXCLUDE_FROM_ALL)

# Its world is a library of its own, with cases that run without a window; the piece draws it and takes the player's hand.
add_library(realm-sim STATIC sim.cpp attacks.cpp minds.cpp content.cpp plan.cpp growth.cpp town.cpp web.cpp sites.cpp)
target_include_directories(realm-sim PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(realm-sim PUBLIC zengine living-grid living-waves living-timeline living-tree)
target_compile_features(realm-sim PUBLIC cxx_std_23)
zen_detail_same_runtime(realm-sim)

living_add_piece_with_parts(realm realm.cpp draw.cpp menus.cpp
  PARTS realm-sim living-timeline-ui
  ABOUT "Version ${PROJECT_VERSION}. The realm: a keep to hold against enemy bases in turns that you plan, on a wide map. Heroes are given their routes unseen, committed a second at a time, and grow by what they dare."
  SOURCE "the Git repository realm, which whoever gave you this .zip has; it has no public address yet.")

# Its tests: ctest --test-dir build -C Release -L realm --output-on-failure
option(REALM_TESTS "The realm's tests, and the program that plays whole realms by a policy" ${PROJECT_IS_TOP_LEVEL})
if(REALM_TESTS)
  enable_testing()
  add_executable(test-realm-sim test_sim.cpp)
  target_link_libraries(test-realm-sim PRIVATE realm-sim)
  add_executable(realm-balance balance.cpp) # a whole realm played with a plain policy, a line a day
  target_link_libraries(realm-balance PRIVATE realm-sim)
  zen_detail_same_runtime(test-realm-sim realm-balance)
  add_test(NAME realm-sim COMMAND test-realm-sim)
  zen_add_test(test-realm tests/test_realm.cpp draw.cpp menus.cpp)
  target_link_libraries(test-realm PRIVATE realm-sim living-timeline-ui)
  set_property(TEST realm-sim test-realm PROPERTY LABELS realm)
endif()
