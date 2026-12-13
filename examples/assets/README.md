# Shared example assets

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

This directory contains small binary resources shared by the N++ examples. Asset files are not compiler inputs; a program loads them at runtime by a repository-relative path or another path supplied by the user.

| Asset | Known example use |
|---|---|
| beep.wav | Audio and runtime demonstrations |
| cube.obj | 3D model-loading example |
| sprite_sheet.bmp | Sprite and animation demonstration |

Run examples from the repository root unless their source changes the working directory. Before moving or deleting an asset, search both examples/ and docs/ for its filename and verify the loading code.
