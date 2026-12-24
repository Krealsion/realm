# game's second game, `realm` (README.md): a keep held against raids, turn by turn, each turn planned.
# Its world (`realm-sim`) is a library of its own with cases that run without a window; the piece
# draws it and takes the player's hand.

add_library(realm-sim STATIC sim.cpp attacks.cpp minds.cpp content.cpp plan.cpp growth.cpp town.cpp web.cpp sites.cpp)
target_include_directories(realm-sim PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(realm-sim PUBLIC zengine living-grid living-waves living-timeline living-tree)
target_compile_features(realm-sim PUBLIC cxx_std_23)

add_executable(test-realm-sim test_sim.cpp)
target_link_libraries(test-realm-sim PRIVATE realm-sim)
add_executable(realm-balance balance.cpp) # a whole realm played with a plain policy, a line a day
target_link_libraries(realm-balance PRIVATE realm-sim)
if(COMMAND zen_detail_same_runtime)
  zen_detail_same_runtime(realm-sim test-realm-sim realm-balance)
endif()
add_test(NAME realm-sim COMMAND test-realm-sim)

# The piece: the world drawn, and the player's hand.
living_add_piece(realm realm.cpp draw.cpp menus.cpp)
target_link_libraries(realm PRIVATE realm-sim living-timeline-ui)
