# std.image

Texture resource and drawing helpers from the optional graphics runtime.

| Function | Description |
|---|---|
| image_load(path) | Loads an image texture and returns a handle |
| image_unload(handle) | Releases the texture |
| image_width(handle), image_height(handle) | Reads texture dimensions |
| image_ready(handle) | Checks for positive dimensions |
| image_draw(handle, x, y, width, height) | Draws a white-tinted texture |
| image_draw_tinted(handle, x, y, width, height, r, g, b, a) | Draws with color/alpha tint |
| image_set_nearest_filter(handle, nearest) | Chooses nearest or linear filtering |
| image_loader_backend() | Reports the configured image-loader backend |

Example:

```npp
import std.image

fn main() {
    let player = image_load("assets/player.png")
    if image_ready(player) {
        image_set_nearest_filter(player, true)
        image_draw(player, 100.0, 80.0,
                   to_f64(image_width(player)),
                   to_f64(image_height(player)))
    }
    image_unload(player)
}
```

This API uses the optional SDL/OpenGL graphics runtime. PNG/JPEG availability
depends on the SDL image loader present in the host build; BMP loading may be
available without the extra image plugin. A texture handle is valid only for
the runtime that created it. This module is not a general-purpose offline
image decoder or pixel-editing API.
