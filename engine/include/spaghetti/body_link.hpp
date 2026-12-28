#pragma once
#include <cstdint>
#include <vector>

#include <spaghetti/physics.hpp>
#include <spaghetti/renderer.hpp>

namespace spaghetti::physics {

    // A physics body that drives a Renderable. After every physics step, body_links_sync copies the
    // body's transform (position + quaternion, no Euler round-trip) into the renderable.
    struct BodyLink {
        uint32_t body;
        renderer::Renderable* renderable;
    };

    struct BodyLinks {
        std::vector<BodyLink> links;
    };

    // Collision body shaped like the renderable's mesh, placed at its position / rotation / scale.
    // Static or Kinematic only (see body_create_from_mesh). Returns INVALID_BODY if the renderable has no
    // model or mesh, or the mesh cannot be turned into a shape. To make a kinematic body drive the
    // visual, follow up with body_link_add.
    uint32_t body_create_from_renderable(World* w, const renderer::Renderable* r, BodyType type);

    void body_link_add(BodyLinks* l, uint32_t body, renderer::Renderable* r);
    void body_link_remove(BodyLinks* l, renderer::Renderable* r);
    void body_links_sync(BodyLinks* l, World* w);
}
