#include <spaghetti/assets.hpp>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "model.hpp"
#include "renderer_impl.hpp"

namespace spaghetti::renderer {
    namespace {
        struct MeshEntry    { mesh::Mesh mesh{}; std::unique_ptr<anim::Skeleton> skeleton; Material material; std::string embedded_tex; uint32_t refs = 0; };
        struct TextureEntry { texture::Texture tex{}; uint32_t refs = 0; };
        struct ModelEntry   { RegisteredModel model; std::string mesh_key, tex_key; uint32_t refs = 0; };
    }

    // unique_ptr: entries keep their address, renderables hold pointers into them
    struct Assets::Impl {
        std::unordered_map<std::string, std::unique_ptr<MeshEntry>> meshes;       // key: file path
        std::unordered_map<std::string, std::unique_ptr<TextureEntry>> textures;  // key: file path, "<white>", or "<model>#embedded"
        std::unordered_map<std::string, std::unique_ptr<ModelEntry>> models;      // key: model name
    };

    namespace {
        constexpr const char* WHITE_KEY = "<white>";

        TextureEntry* texture_acquire(Assets* a, Renderer* r, const std::string& key,
                                              const uint8_t* mem, uint32_t mem_size) {
            auto it = a->impl->textures.find(key);
            if (it != a->impl->textures.end()) { it->second->refs++; return it->second.get(); }

            auto e = std::make_unique<TextureEntry>();
            bool ok;
            if (key == WHITE_KEY)  ok = texture::texture_create_solid(&e->tex, &r->impl->gpu, 0xFFFFFFFFu);
            else if (mem)          ok = texture::texture_load_memory(&e->tex, &r->impl->gpu, mem, mem_size);
            else                   ok = texture::texture_load(&e->tex, &r->impl->gpu, key.c_str());
            if (!ok) return nullptr;
            e->refs = 1;
            return a->impl->textures.emplace(key, std::move(e)).first->second.get();
        }

        void texture_release(Assets* a, Renderer* r, const std::string& key) {
            auto it = a->impl->textures.find(key);
            if (it == a->impl->textures.end()) return;
            if (--it->second->refs == 0) {
                texture::texture_destroy(&it->second->tex, &r->impl->gpu);
                a->impl->textures.erase(it);
            }
        }

        void mesh_release(Assets* a, Renderer* r, const std::string& key) {
            auto it = a->impl->meshes.find(key);
            if (it == a->impl->meshes.end()) return;
            if (--it->second->refs == 0) {
                mesh::mesh_destroy(&it->second->mesh, &r->impl->gpu);
                if (!it->second->embedded_tex.empty()) texture_release(a, r, it->second->embedded_tex);
                a->impl->meshes.erase(it);
            }
        }

        // Loads the glTF and its (optional) embedded texture. The mesh entry owns one ref on the embedded texture.
        MeshEntry* mesh_acquire(Assets* a, Renderer* r, const char* path) {
            auto it = a->impl->meshes.find(path);
            if (it != a->impl->meshes.end()) { it->second->refs++; return it->second.get(); }

            model::MeshData md {};
            if (!model::model_load(&md, path)) { SDL_Log("assets: could not load model %s", path); return nullptr; }

            auto e = std::make_unique<MeshEntry>();
            const bool ok = mesh::mesh_create(&e->mesh, &r->impl->gpu, md.verts, md.vcount, md.idx, md.icount,
                                             md.skin.empty() ? nullptr : md.skin.data());
            e->skeleton = std::move(md.skeleton);
            e->material.base_color = md.material.base_color;
            e->material.roughness = md.material.roughness;
            if (ok) {
                if (md.material.image) {
                    e->embedded_tex = std::string(path) + "#embedded";
                    if (!texture_acquire(a, r, e->embedded_tex, md.material.image, md.material.image_size)) e->embedded_tex.clear();
                } else if (md.material.image_path[0]) {
                    e->embedded_tex = md.material.image_path;
                    if (!texture_acquire(a, r, e->embedded_tex, nullptr, 0)) e->embedded_tex.clear();
                }
            }
            model::model_free(&md);
            if (!ok) { SDL_Log("assets: could not upload model %s", path); return nullptr; }

            e->refs = 1;
            return a->impl->meshes.emplace(path, std::move(e)).first->second.get();
        }
    }

    RegisteredModel* assets_load_model(Assets* a, Renderer* r, const char* name,
                                       const char* model_path, const char* tex_path) {
        if (!a->impl) a->impl = new Assets::Impl();
        auto existing = a->impl->models.find(name);
        if (existing != a->impl->models.end()) { existing->second->refs++; return &existing->second->model; }

        MeshEntry* me = mesh_acquire(a, r, model_path);
        if (!me) return nullptr;

        std::string tex_key;
        TextureEntry* te = nullptr;
        if (tex_path) {
            tex_key = tex_path;
            te = texture_acquire(a, r, tex_key, nullptr, 0);
        } else if (!me->embedded_tex.empty()) {
            tex_key = me->embedded_tex;
            te = texture_acquire(a, r, tex_key, nullptr, 0);   // already loaded by the mesh: just another ref
        } else {
            tex_key = WHITE_KEY;
            te = texture_acquire(a, r, tex_key, nullptr, 0);
        }
        if (!te) {
            SDL_Log("assets: could not load texture for model '%s'", name);
            mesh_release(a, r, model_path);
            return nullptr;
        }

        auto m = std::make_unique<ModelEntry>();
        m->model.mesh = &me->mesh;
        m->model.skeleton = me->skeleton.get();
        m->model.tex = &te->tex;
        m->model.material = me->material;
        m->mesh_key = model_path;
        m->tex_key = tex_key;
        m->refs = 1;
        return &a->impl->models.emplace(name, std::move(m)).first->second->model;
    }

    RegisteredModel* assets_create_model(Assets* a, Renderer* r, const char* name, const MeshVertex* verts, uint32_t count) {
        if (!a->impl) a->impl = new Assets::Impl();
        if (count < 3 || count % 3 != 0 || a->impl->models.contains(name)) return nullptr;
        std::vector<pipelines::Vertex> v(count);
        std::vector<uint32_t> idx(count);
        for (uint32_t i = 0; i < count; i++) {
            v[i] = {verts[i].pos, verts[i].normal, verts[i].color, glm::vec2(0.0f), verts[i].normal};
            idx[i] = i;
        }
        auto e = std::make_unique<MeshEntry>();
        if (!mesh::mesh_create(&e->mesh, &r->impl->gpu, v.data(), count, idx.data(), count)) return nullptr;
        e->refs = 1;
        TextureEntry* te = texture_acquire(a, r, WHITE_KEY, nullptr, 0);
        if (!te) { mesh::mesh_destroy(&e->mesh, &r->impl->gpu); return nullptr; }
        const std::string key = std::string("<code>") + name;
        auto m = std::make_unique<ModelEntry>();
        m->model.mesh = &e->mesh;
        m->model.tex = &te->tex;
        m->model.material = e->material;
        m->mesh_key = key;
        m->tex_key = WHITE_KEY;
        m->refs = 1;
        a->impl->meshes.emplace(key, std::move(e));
        return &a->impl->models.emplace(name, std::move(m)).first->second->model;
    }

    RegisteredModel* assets_find_model(Assets* a, const char* name) {
        if (!a->impl) return nullptr;
        auto it = a->impl->models.find(name);
        return it == a->impl->models.end() ? nullptr : &it->second->model;
    }

    void assets_release_model(Assets* a, Renderer* r, const char* name) {
        if (!a->impl) return;
        auto it = a->impl->models.find(name);
        if (it == a->impl->models.end() || --it->second->refs > 0) return;
        const std::string mesh_key = it->second->mesh_key, tex_key = it->second->tex_key;
        a->impl->models.erase(it);
        texture_release(a, r, tex_key);
        mesh_release(a, r, mesh_key);
    }

    void assets_destroy(Assets* a, Renderer* r) {
        if (!a->impl) return;
        a->impl->models.clear();
        for (auto& [k, m] : a->impl->meshes) mesh::mesh_destroy(&m->mesh, &r->impl->gpu);
        for (auto& [k, t] : a->impl->textures) texture::texture_destroy(&t->tex, &r->impl->gpu);
        a->impl->meshes.clear();
        a->impl->textures.clear();
        delete a->impl;
        a->impl = nullptr;
    }
}
