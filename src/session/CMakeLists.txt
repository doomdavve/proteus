# SV1b: the sandbox save's byte format. Buffers only: no files and no Lua (plugin data only).
add_library(proteus_sandbox_save STATIC boat_sandbox_save.c boat_sandbox_save.h)
target_link_libraries(proteus_sandbox_save PUBLIC proteus_plugin_data)
target_compile_options(proteus_sandbox_save PRIVATE ${PROTEUS_WARNINGS})

add_library(proteus_work_session STATIC boat_work_session.c boat_work_session.h)
# The work session steps the package's objective, so it links the Lua host.
target_link_libraries(proteus_work_session PUBLIC proteus_sandbox_save proteus_plugins
  proteus_boat_core)
target_compile_options(proteus_work_session PRIVATE ${PROTEUS_WARNINGS})

# L3: the working harbour's private local endpoint (authority session, client mirror, memory
# transport). It links the work session's Lua; proteus_boat_net never links it.
add_library(proteus_work_local STATIC boat_work_local.c boat_work_local.h)
target_link_libraries(proteus_work_local PUBLIC proteus_work_session proteus_boat_net)
target_compile_options(proteus_work_local PRIVATE ${PROTEUS_WARNINGS})

add_library(proteus_work_save STATIC boat_work_save.c boat_work_save.h
  boat_work_menu.c boat_work_menu.h)
target_link_libraries(proteus_work_save PUBLIC proteus_work_session proteus_file)
target_compile_options(proteus_work_save PRIVATE ${PROTEUS_WARNINGS})

# The folder of the worlds the player has made: listing, naming and deleting their packs.
add_library(proteus_made_worlds STATIC boat_made_worlds.c boat_made_worlds.h)
target_link_libraries(proteus_made_worlds PUBLIC proteus_file)
target_compile_options(proteus_made_worlds PRIVATE ${PROTEUS_WARNINGS})

# What the player has seen of a world, and its file.
add_library(proteus_chart_save STATIC boat_chart_save.c boat_chart_save.h)
target_link_libraries(proteus_chart_save PUBLIC proteus_boat_core proteus_made_worlds)
target_compile_options(proteus_chart_save PRIVATE ${PROTEUS_WARNINGS})

# Calling at the places of a generated world. It runs the package's Lua.
add_library(proteus_calls STATIC boat_calls.c boat_calls.h boat_calls_save.c boat_calls_save.h)
target_link_libraries(proteus_calls PUBLIC proteus_plugins proteus_boat_core proteus_made_worlds)
target_compile_options(proteus_calls PRIVATE ${PROTEUS_WARNINGS})

# Single-player session orchestration and replay persistence.
add_library(proteus_boat_session STATIC boat_replay.c boat_session.c boat_radio_log.c boat_radio_log.h boat_radio_quips.c boat_radio_quips.h)
target_link_libraries(proteus_boat_session PUBLIC proteus_scene proteus_file)
target_compile_options(proteus_boat_session PRIVATE ${PROTEUS_WARNINGS})
