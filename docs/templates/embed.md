# embed

`npp new MyHost --template embed` creates a minimal C++ host and a script `script.npp`.

The host registers the native `log` function, sets an instruction budget, loads N++ source code, and calls `score`.

Build after installing N++ with `cmake --install`:

```
cmake -S MyHost -B MyHost/build
cmake --build MyHost/build
./MyHost/build/embed_example
```

See [docs/embedding.md](../embedding.md).
