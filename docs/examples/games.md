# N++ game examples

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

The examples in this directory demonstrate a range of small game and interactive-programming patterns. They are learning projects and runtime samples, not production game engines or proof that every backend supports every graphics API.

## Neon Survivor

examples/neon_survivor.npp is a small arena-survival example. It demonstrates player movement, mouse aiming/shooting, simple enemies, projectile slots, score/wave/health state, pause, and a game-over flow.

~~~sh
npp check examples/neon_survivor.npp
npp run examples/neon_survivor.npp
~~~

## Terminal Arena

examples/npp_arena.npp is a text-mode turn-based hero-versus-boss simulation. It demonstrates state updates and command-driven combat; it is not a real-time multiplayer arena game.

examples/terminal_game.npp draws a simple player in a terminal grid, accepts movement input, and updates a counter. Terminal input behavior can vary between shells and operating systems.

## Vector Lab

examples/vector_lab.npp is a small playable arena sample using vector, collision, and animation helpers. Move with WASD or arrow keys, slide around obstacles, and collect the beacon.

~~~sh
npp check examples/vector_lab.npp
npp run examples/vector_lab.npp
~~~

## Tilemap platformer

examples/game2d_platformer.npp is a no-external-art platformer demonstration using std.tilemap. It includes grid platforms, horizontal and vertical collision handling, gravity, jumping, and a simple colored tile renderer.

examples/game2d_starter.npp is a smaller starting point for the 2D helper modules. Its source is intended to be adapted rather than treated as a finished game.

## Native graphics and applications

examples/native_graphics_game.npp demonstrates a 2D movement loop and primitive drawing. examples/ui_playground.npp demonstrates controls and layout helpers. examples/npp_paint.npp and examples/npp_editor.npp are larger application examples.

These samples require the corresponding native runtime features. SDL2 and companion libraries must be present for graphics, audio, font, and UI APIs to work.
