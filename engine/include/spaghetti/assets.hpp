#pragma once
#include <spaghetti/renderer.hpp>

// Handle-free but shared and reference-counted: every mesh file and texture file is loaded once,
// models are looked up by name. Entity types ask for "cube" / "duck" instead of being handed pointers.
namespace spaghetti::renderer {

    struct Assets {
        struct Impl;               // private: the mesh / texture / model tables
        Impl* impl = nullptr;      // created on first load
    };

    // Registers `name`, loading the mesh and texture if they are not loaded yet; each call adds a reference.
    // tex_path == nullptr: use the texture inside the glTF (or plain white if it has none).
    // Returns nullptr and logs the reason on failure; nothing stays half-loaded and the renderer is untouched.
    RegisteredModel* assets_load_model(Assets* a, Renderer* r, const char* name,
                                       const char* model_path, const char* tex_path = nullptr);

    // A mesh built in code (terrain). Three vertices per triangle, counter-clockwise.
    struct MeshVertex { glm::vec3 pos, normal, color; };
    RegisteredModel* assets_create_model(Assets* a, Renderer* r, const char* name, const MeshVertex* verts, uint32_t count);

    RegisteredModel* assets_find_model(Assets* a, const char* name);          // no reference taken; nullptr if unknown
    void assets_release_model(Assets* a, Renderer* r, const char* name);     // drops a reference, frees GPU data at zero
    void assets_destroy(Assets* a, Renderer* r);                               // frees everything that is left
}
