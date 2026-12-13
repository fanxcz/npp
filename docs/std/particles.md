# std.particles

Particle helpers over the optional SDL/OpenGL graphics runtime.

| Function | Description |
|---|---|
| particles_create(x, y, vx, vy, lifetime, size, r, g, b, a) | Creates a particle and returns its handle |
| particles_alive(handle) | Checks whether the particle is alive |
| particles_update(delta_seconds) | Integrates motion and reduces lifetime |
| particles_draw() | Draws all live particles |
| particles_destroy(handle) | Removes one particle |
| particles_clear() | Removes all particles |

Example:

```npp
import std.particles

fn main() {
    let spark = particles_create(20.0, 20.0, 10.0, -30.0, 0.8, 3.0,
                                 1.0, 0.7, 0.2, 1.0)
    particles_update(0.016)
    particles_draw()
    if !particles_alive(spark) {
        particles_destroy(spark)
    }
}
```

Positions, velocities, size and color are stored by the runtime. Lifetime and
delta-time values are in seconds. Drawing requires an initialized graphics
window; creation, update and lifetime queries do not open a window themselves.
The runtime currently provides simple particles, not emitters, forces,
collision response or GPU particle simulation.
