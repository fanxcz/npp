# std.noise

Pure-N++ deterministic procedural noise helpers.

| Function | Description |
|---|---|
| noise1d_value(x, seed) | Smooth one-dimensional value noise |
| noise2d_value(x, y, seed) | Bilinearly interpolated 2D value noise |
| noise2d_perlin(x, y, seed) | 2D gradient Perlin noise |
| noise2d_fbm(x, y, seed, octaves, frequency, lacunarity, gain) | Fractal Brownian motion over Perlin noise |

All noise functions are deterministic for the same coordinates and seed.
The 2D noise functions return normalized values in `[0.0, 1.0]`. fBm
clamps the octave count to 1..12 and normalizes by the accumulated amplitude.

Example:

```npp
import std.noise

fn main() {
    let height = noise2d_fbm(12.5, 48.25, 2026, 5, 0.04, 2.0, 0.5)
    print(str_f64(height))
}
```

The gradient implementation is classic 2D Perlin-style gradient noise,
not Simplex noise. It is intended for deterministic terrain, texture and
gameplay generation; it is not cryptographic or statistically certified
randomness. The integer lattice hash folds coordinates and seed to 16 bits,
so patterns repeat when lattice coordinates wrap modulo 65,536.
