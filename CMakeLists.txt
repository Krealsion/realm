# realm, a keep held against raids, an application for WeaverOS (README.md says how it is built and put in).
#
#   python weaveros.py make <this folder>      in the folder of WeaverOS: realm.zip, for its box
#
# or by hand, native, with its tests:
#
#   cmake -S . -B build -DWEAVEROS_DIR=<the source of WeaverOS>
#   cmake --build build --config Release --parallel
#   ctest --test-dir build -C Release -L realm --output-on-failure
cmake_minimum_required(VERSION 3.28...4.2) # what Ubuntu 24.04 has; on Windows WeaverOS wants 4.2, and says so
project(realm VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(WEAVEROS_DIR "" CACHE PATH "The source of WeaverOS: this is built for the session of that version")
if(NOT WEAVEROS_DIR)
  set(WEAVEROS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../WeaverOS") # not kept, so that it is looked for again
endif()
if(NOT EXISTS "${WEAVEROS_DIR}/cmake/chain.cmake")
  message(FATAL_ERROR "There is no WeaverOS at ${WEAVEROS_DIR}, or an older one. Put its source there, or say where it is: -DWEAVEROS_DIR=<folder>")
endif()
add_subdirectory("${WEAVEROS_DIR}" weaveros EXCLUDE_FROM_ALL)
weaveros_stands_on() # zengine-parts, as stands-on.json says

# Its world is a library of its own, with cases that run without a window; the piece draws it and takes the player's hand.
add_library(realm-sim STATIC sim.cpp attacks.cpp minds.cpp content.cpp plan.cpp growth.cpp town.cpp web.cpp sites.cpp)
target_include_directories(realm-sim PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(realm-sim PUBLIC zengine living-waves living-tree)
target_compile_features(realm-sim PUBLIC cxx_std_23)
set_target_properties(realm-sim PROPERTIES POSITION_INDEPENDENT_CODE ON) # on Linux the piece is a shared library, which takes no other
zen_detail_same_runtime(realm-sim)

living_add_piece(realm realm.cpp draw.cpp menus.cpp
  PARTS realm-sim
  ABOUT "The Realm: a keep to hold against enemy bases in turns that you plan, on a wide map. Heroes are given their routes unseen, committed a second at a time, and grow by what they dare."
  SOURCE "https://github.com/Krealsion/realm")

option(REALM_TESTS "The realm's tests, and the program that plays whole realms by a policy" ${PROJECT_IS_TOP_LEVEL})
if(REALM_TESTS)
  enable_testing()
  add_executable(test-realm-sim test_sim.cpp)
  target_link_libraries(test-realm-sim PRIVATE realm-sim)
  add_executable(realm-balance balance.cpp) # a whole realm played with a plain policy, a line a day
  target_link_libraries(realm-balance PRIVATE realm-sim)
  add_executable(test-timeline tests/test_timeline.cpp)
  target_include_directories(test-timeline PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  zen_detail_same_runtime(test-realm-sim realm-balance test-timeline)
  add_test(NAME realm-sim COMMAND test-realm-sim)
  add_test(NAME test-timeline COMMAND test-timeline)
  zen_add_test(test-realm tests/test_realm.cpp draw.cpp menus.cpp)
  target_link_libraries(test-realm PRIVATE realm-sim)
  set_property(TEST realm-sim test-timeline test-realm PROPERTY LABELS realm)
endif()
