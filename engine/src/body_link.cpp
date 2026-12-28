#include <spaghetti/body_link.hpp>

#include "renderer/mesh.hpp"

namespace spaghetti::physics {

    uint32_t body_create_from_renderable(World* w, const renderer::Renderable* r, BodyType type) {
        if (!r->model || !r->model->mesh || r->model->mesh->collision_positions.empty()) {
            SDL_Log("body_create_from_renderable: renderable has no mesh data");
            return INVALID_BODY;
        }
        const mesh::Mesh* m = r->model->mesh;
        return body_create_from_mesh(w, m->collision_positions.data(), sizeof(glm::vec3),
                                     uint32_t(m->collision_positions.size()),
                                     m->collision_indices.data(), uint32_t(m->collision_indices.size()),
                                     r->position, r->rotation, type, r->scale);
    }

    void body_link_add(BodyLinks* l, uint32_t body, renderer::Renderable* r) {
        l->links.push_back({body, r});
    }

    void body_link_remove(BodyLinks* l, renderer::Renderable* r) {
        std::erase_if(l->links, [r](const BodyLink& b) { return b.renderable == r; });
    }

    void body_links_sync(BodyLinks* l, World* w) {
        for (const BodyLink& b : l->links) {
            glm::vec3 pos;
            glm::quat rot;
            body_get_transform(w, b.body, &pos, &rot);
            renderer::renderable_push(b.renderable, pos, rot);
        }
    }
}
