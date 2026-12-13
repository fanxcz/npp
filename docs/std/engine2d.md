# `std.engine2d`

Core convenience wrappers for the existing runtime window, frame loop, input and primitive drawing calls.

- `engine2d_init(width, height, title) -> bool`
- `engine2d_shutdown()`
- `engine2d_begin_frame(red, green, blue, alpha)`: polls events, begins drawing and clears the frame.
- `engine2d_end_frame()`
- `engine2d_delta_time() -> f64`: clamps the runtime delta time to 0–0.05 seconds.
- `engine2d_key_down(key) -> bool`: held keyboard state.
- `engine2d_key_pressed(key) -> bool`: non-repeated key-down edge for the current event-poll frame.
- `engine2d_should_close() -> bool`
- `engine2d_has_focus() -> bool`: false when another window has keyboard focus; useful for auto-pause.
- `engine2d_gamepad_count() -> i64`, `engine2d_gamepad_connected(index) -> bool`: optional SDL controller discovery.
- `engine2d_gamepad_axis(index, axis) -> f64`: normalised -1..1 stick/trigger value.
- `engine2d_gamepad_button(index, button) -> bool`: held controller button (SDL indices: 0 A/Cross, 1 B/Circle, 2 X/Square, 7 Start).
- Key names also accept `+`, `-`, `[` and `]` for volume and menu shortcuts.
- `engine2d_mouse_x() -> f64`, `engine2d_mouse_y() -> f64`
- `engine2d_mouse_down(button) -> bool`: held state.
- `engine2d_mouse_clicked(button) -> bool`: one-frame press.
- `engine2d_mouse_over(x, y, width, height) -> bool`
- `engine2d_mouse_clicked_in(x, y, width, height) -> bool`: hover plus one-frame press, the usual button/card check.
- `engine2d_draw_rect(...)`, `engine2d_draw_circle(...)`, `engine2d_draw_text(...)`, `engine2d_draw_line(...)`
- `engine2d_vsync(enabled)`

Textures/sprites, camera, sound, tilemap storage/rendering and collision are in their own modules. These wrappers are a convenience API, not a separate graphics backend.
