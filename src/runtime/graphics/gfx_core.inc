// Window / events ------------------------------------------------------------
bool npp_gfx_init(int64_t w, int64_t h, const char* title) {
    return init_graphics(int(w), int(h), title);
}
const char* npp_gfx_error() {
    return gGraphicsError.c_str();
}
void npp_gfx_shutdown() {
    shutdown_graphics();
}
bool npp_gfx_should_close() {
    return gClose;
}
void npp_gfx_poll() {
    process_events();
}
int64_t npp_gfx_event_type() {
    return gLastEvent;
}
int64_t npp_gfx_event_key() {
    return gLastKey;
}
int64_t npp_gfx_event_mouse_button() {
    return gLastMouseButton;
}
int64_t npp_gfx_event_x() {
    return gLastX;
}
int64_t npp_gfx_event_y() {
    return gLastY;
}
double npp_gfx_mouse_x() {

    if (gGraphics && SDL_GetMouseState) {

        int x = 0;

        int y = 0;

        SDL_GetMouseState(&x, &y);

        gLastX = x;

        gLastY = y;
    }

    double uiX = 0.0;

    double uiY = 0.0;

    window_to_ui(static_cast<double>(gLastX), static_cast<double>(gLastY), uiX, uiY);

    return uiX;
}

double npp_gfx_mouse_y() {

    if (gGraphics && SDL_GetMouseState) {

        int x = 0;

        int y = 0;

        SDL_GetMouseState(&x, &y);

        gLastX = x;

        gLastY = y;
    }

    double uiX = 0.0;

    double uiY = 0.0;

    window_to_ui(static_cast<double>(gLastX), static_cast<double>(gLastY), uiX, uiY);

    return uiY;
}
bool npp_gfx_mouse_down(int64_t button) {
    if (button < 0 || button >= int64_t(gMouseButtons.size()))
        return false;
    if (gGraphics && SDL_GetMouseState) {
        int x, y;
        uint32_t b = SDL_GetMouseState(&x, &y);
        return button > 0 && (b & (1u << uint32_t(button - 1))) != 0;
    }
    return gMouseButtons[size_t(button)] != 0;
}
// True only on the frame a button went down. Use this for buttons and cards
// so one physical click cannot trigger the same action twice.
bool npp_gfx_mouse_clicked(int64_t button) {
    if (button < 0 || button >= int64_t(gMouseClickedButtons.size()))
        return false;
    return gMouseClickedButtons[size_t(button)] != 0;
}
bool npp_gfx_key_down(const char* name) {
    if (!gGraphics || !SDL_GetKeyboardState)
        return false;
    int64_t sc = scancode_for(name);
    if (sc < 0)
        return false;
    int n = 0;
    const uint8_t* k = SDL_GetKeyboardState(&n);
    return sc < n && k != nullptr && k[sc] != 0;
}

bool npp_gfx_key_pressed(const char* name) {
    if (!gGraphics)
        return false;
    const int64_t sc = scancode_for(name);
    if (sc < 0 || sc >= int64_t(gKeyPressed.size()))
        return false;
    return gKeyPressed[size_t(sc)] != 0;
}
double npp_gfx_dt() {
    double n = now_seconds();
    double d = gLastFrame ? n - gLastFrame : 0.0;
    gLastFrame = n;
    return d;
}
bool npp_gfx_event_is(const char* name) {
    if (!name)
        return false;
    std::string s(name);
    if (s == "quit")
        return gLastEvent == int(SDL_QUIT);
    if (s == "key_down")
        return gLastEvent == int(SDL_KEYDOWN);
    if (s == "key_up")
        return gLastEvent == int(SDL_KEYUP);
    if (s == "mouse_move")
        return gLastEvent == int(SDL_MOUSEMOTION);
    if (s == "mouse_down")
        return gLastEvent == int(SDL_MOUSEBUTTONDOWN);
    if (s == "mouse_up")
        return gLastEvent == int(SDL_MOUSEBUTTONUP);
    if (s == "window")
        return gLastEvent == int(SDL_WINDOWEVENT);
    return false;
}
void npp_gfx_set_ui_resolution(double width, double height) {

    if (width <= 0.0 || height <= 0.0) {

        gUiWidth = 0.0;

        gUiHeight = 0.0;

    } else {

        gUiWidth = width;

        gUiHeight = height;
    }

    if (gGraphics) {
        if (gSoftware2D) {
            update_window_metrics();
            apply_software_layout();
        } else {
            apply_2d_viewport();
            setup_2d();
        }
    }
}

int64_t npp_gfx_width() {
    return gWidth;
}
int64_t npp_gfx_height() {
    return gHeight;
}
bool npp_gfx_window_focused() {
    // Headless runs and SDL builds without GetWindowFlags should never
    // trigger an accidental focus-loss pause.
    if (!gWindow || !SDL_GetWindowFlags)
        return true;
    // SDL_WINDOW_INPUT_FOCUS == 0x00000040u
    return (SDL_GetWindowFlags(gWindow) & 0x00000040u) != 0;
}
int64_t npp_gfx_gamepad_count() {
    return SDL_NumJoysticks ? SDL_NumJoysticks() : 0;
}
bool npp_gfx_gamepad_connected(int64_t index) {
    if (!SDL_NumJoysticks || !SDL_IsGameController || index < 0)
        return false;
    return index < SDL_NumJoysticks() && SDL_IsGameController(int(index)) != 0;
}
double npp_gfx_gamepad_axis(int64_t index, int64_t axis) {
    if (!gGamepad || index != 0 || !SDL_GameControllerGetAxis)
        return 0.0;
    if (SDL_GameControllerUpdate)
        SDL_GameControllerUpdate();
    double value = double(SDL_GameControllerGetAxis(gGamepad, int(axis))) / 32768.0;
    if (value < -1.0)
        value = -1.0;
    if (value > 1.0)
        value = 1.0;
    return value;
}
bool npp_gfx_gamepad_button(int64_t index, int64_t button) {
    if (!gGamepad || index != 0 || !SDL_GameControllerGetButton)
        return false;
    if (SDL_GameControllerUpdate)
        SDL_GameControllerUpdate();
    return SDL_GameControllerGetButton(gGamepad, int(button)) != 0;
}
bool npp_gfx_vsync(bool enabled) {
    if (!gGraphics)
        return false;
    if (gSoftware2D)
        return true;
    return SDL_GL_SetSwapInterval && SDL_GL_SetSwapInterval(enabled ? 1 : 0) == 0;
}
void npp_gfx_set_title(const char* title) {
    if (gWindow && title && SDL_SetWindowTitle)
        SDL_SetWindowTitle(gWindow, title);
}

void npp_gfx_fullscreen(bool enabled) {
    if (!gWindow || !SDL_SetWindowFullscreen)
        return;
    if (SDL_SetWindowFullscreen(gWindow, enabled ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0u) != 0) {
        gGraphicsError = std::string("fullscreen failed: ") + sdl_error();
    }
}

void npp_gfx_maximize() {
    if (gWindow && SDL_MaximizeWindow)
        SDL_MaximizeWindow(gWindow);
}

void npp_gfx_restore() {
    if (gWindow && SDL_RestoreWindow)
        SDL_RestoreWindow(gWindow);
}
