# std.ecs

A convenience facade over the current built-in 2D entity store.

| Function | Description |
|---|---|
| ecs2d_create() | Creates an entity and returns its ID |
| ecs2d_destroy(id) | Destroys an entity |
| ecs2d_alive(id) | Checks whether an entity exists |
| ecs2d_set_position(id, x, y) | Sets position |
| ecs2d_set_velocity(id, vx, vy) | Sets velocity |
| ecs2d_set_size(id, width, height) | Sets dimensions |
| ecs2d_set_color(id, r, g, b, a) | Sets tint/alpha |
| ecs2d_set_texture(id, texture) | Assigns a texture handle |
| ecs2d_update(dt) | Integrates velocity |
| ecs2d_draw() | Draws all live entities |
| ecs2d_collides(a, b) | Tests entity AABB overlap |
| ecs2d_x(id), ecs2d_y(id) | Reads position |
| ecs2d_count() | Number of live entities stored |

Example:

```npp
import std.ecs

fn main() {
    let player = ecs2d_create()
    ecs2d_set_position(player, 32.0, 48.0)
    ecs2d_set_velocity(player, 20.0, 0.0)
    ecs2d_set_size(player, 24.0, 24.0)

    ecs2d_update(0.5)
    print(str_f64(ecs2d_x(player)))
    ecs2d_destroy(player)
}
```

Despite the module name, this is not a generic Entity Component System:
entities have a fixed set of fields in the current runtime. There is no
user-defined component registration, queries, archetypes, systems scheduler,
parent hierarchy or serialization. Drawing requires an initialized graphics
runtime; entity data and movement can be used without opening a window.
