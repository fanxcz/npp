# std.input

Keyboard, mouse and window-event helpers for the SDL graphics runtime.

| Function | Description |
|---|---|
| input_poll() | Polls pending window/input events |
| input_key_down(key) | Checks whether a key is held |
| input_key_pressed(key) | Checks whether a key was pressed this frame |
| input_mouse_x(), input_mouse_y() | Current mouse coordinates |
| input_mouse_down(button) | Checks whether a mouse button is held |
| input_mouse_clicked(button) | Checks whether a mouse button was clicked this frame |
| input_event_type() | Current event type code |
| input_event_key() | Key code of the current event |
| input_event_mouse_button() | Mouse-button code of the current event |
| input_event_x(), input_event_y() | Coordinates associated with the current event |
| input_event_is(name) | Checks the named event type |
| input_cursor_visible(visible) | Shows/hides the system cursor |

Call input_poll() once per frame before reading input state. Key names and
event names are interpreted by the SDL runtime; use the names demonstrated by
the game examples and runtime documentation.

The current module exposes keyboard and mouse input only. It does not expose
gamepad/controller devices, text-input composition, touch gestures or a
platform-independent input mapping layer. A graphics window must be initialized
for meaningful window input.
