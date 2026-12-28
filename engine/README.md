# Spaghetti engine (static library)

```cmake
add_subdirectory(engine)                      # or the whole repo as a subproject
target_link_libraries(MyGame PRIVATE Spaghetti::Engine)
```

```cpp
#include <spaghetti/engine.hpp>               // + physics, renderer, entity, input, assets, body_link
```

## The boundary

| | Where | Rule |
|---|---|---|
| Public API | `include/spaghetti/` | What a game may use. SDL3 and glm appear in it and are therefore public dependencies. |
| Private | `src/` | Jolt, cgltf, stb, GPU device / pipelines / meshes / textures. Never include these from a game. |

- Jolt never appears in a public header. `physics::World`, `Character`, `Renderer`, `Assets` are opaque (`Impl*`).
- The engine never includes anything from `game/`.
- Meshes, textures and GPU buffers are reachable only through `RegisteredModel` / `Renderable` and the `assets_*` / `renderer_*` functions.

## Using it

`Engine` owns the renderer, physics world, input, assets and the fixed-step loop. A game fills in `engine::GameHooks`
(`init`, `fixed_update`, `frame_update`, `after_step`, `shutdown`) and calls `engine_run`. See `game/` for a complete example.

## Known limits

- Compiled shaders are found through a path baked in at build time (`SPAGHETTI_SHADER_DIR`, falling back to `./shaders/compiled`),
  so the engine runs from any directory. Game assets are still loaded relative to the working directory.
- There is no `install()` / `find_package` support yet, only `add_subdirectory`.
