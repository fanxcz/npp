# Example categories for the build-and-run matrix.
# run: stdin is fed one line, stdout must match across backends.
# gui: event loop; a timeout means it ran without crashing.
# gl: needs a real GL context, dummy video driver cannot provide one.
# check: library source or legacy snapshot; no standalone execution.

set(EXAMPLE_RUN
    arrays
    break_continue
    control_flow
    else_if
    enums_match
    factorial
    float
    hello
    imports
    lists_demo
    memory
    npp_arena
    pointers
    structs
    sys_demo
    text_tools
)

set(EXAMPLE_GUI
    audio_demo
    fonts_demo
    game2d_platformer
    game2d_starter
    interactive_cli
    native_app
    native_graphics_game
    neon_survivor
    npp_editor
    npp_focus
    npp_paint
    npp_showcase
    task_manager
    terminal_game
    ui_playground
    ultimate_showcase
    vector_lab
)

set(EXAMPLE_GL
    model_demo
    native_3d
    particles_demo
)

set(EXAMPLE_CHECK
    cheat_engine
    collections_demo
    env_shell_demo
    ffi
    new_features_demo
    terminal_menu
    npp_v1_full_stack
    random_demo
    timer_demo
    utility
    v080_game_framework
    v080_runtime_showcase
)

set(EXAMPLE_TEMPLATES
    3d app cli editor game library paint server
)
