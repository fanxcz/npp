# `std.projectile2d`

Small value-based projectile simulation for 2D games. It is suitable for tower-defense shells, bullets, arrows and simple moving effects. It does not allocate runtime objects or require C++ code: projectile state is an N++ struct and each update returns a new struct value.

## API

- `Projectile2D`: state containing position, velocity, radius, damage, remaining lifetime and active flag.
- `projectile2d_create(x, y, velocity_x, velocity_y, radius, damage, lifetime) -> Projectile2D`: create a projectile. Invalid radius, non-positive damage or non-positive lifetime produce an inactive value.
- `projectile2d_step(projectile, dt, acceleration_x, acceleration_y) -> Projectile2D`: integrate position and velocity. Delta time is clamped to 50 ms; the last update is shortened to the remaining lifetime. Positive Y acceleration points down.
- `projectile2d_is_active(projectile) -> bool`
- `projectile2d_hits_circle(projectile, target_x, target_y, target_radius) -> bool`
- `projectile2d_hits_aabb(projectile, x, y, width, height) -> bool`
- `projectile2d_consume(projectile) -> Projectile2D`: return an inactive copy after a hit.

## Example

```npp
import std.projectile2d

fn main() {
    let mut shell = projectile2d_create(80.0, 140.0, 280.0, -40.0,
                                        5.0, 12, 2.0)
    while projectile2d_is_active(shell) {
        shell = projectile2d_step(shell, 1.0 / 60.0, 0.0, 40.0)
        if projectile2d_hits_circle(shell, 240.0, 120.0, 16.0) {
            print("Target hit for " + str_i64(shell.damage))
            shell = projectile2d_consume(shell)
        }
    }
}
```

This is a simple per-projectile integrator, not a continuous collision solver. For high-speed projectiles, subdivide movement or add a swept/segment collision query; the 50 ms step cap alone does not guarantee that thin targets cannot be skipped.
