#include "model.hpp"
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "../animation_gltf.hpp"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <tuple>
#include <map>
#include <vector>
#include <cstring>
#include <string>

namespace spaghetti::model {

    static const cgltf_accessor* find_attr(const cgltf_primitive* p, cgltf_attribute_type type) {
        for (size_t i = 0; i < p->attributes_count; ++i) {
            if (p->attributes[i].type == type && p->attributes[i].index == 0) {
                return p->attributes[i].data;
            }
        }
        return nullptr;
    }

    static bool primitve_usable(const cgltf_primitive* p) {
        return p->type == cgltf_primitive_type_triangles && find_attr(p, cgltf_attribute_type_position) != nullptr;
    }

    static size_t primitive_index_count(const cgltf_primitive* p) {
        return p->indices ? p->indices->count : find_attr(p, cgltf_attribute_type_position)->count;
    }

    // Weights as bytes that add up to exactly 255: the rounding error goes to the strongest one.
    static pipelines::SkinVertex read_skin(const cgltf_accessor* joints, const cgltf_accessor* weights, size_t v, const std::vector<uint8_t>& remap) {
        cgltf_uint j[4] = {};
        float w[4] = {};
        cgltf_accessor_read_uint(joints, v, j, 4);
        cgltf_accessor_read_float(weights, v, w, 4);
        const float sum = w[0] + w[1] + w[2] + w[3];
        pipelines::SkinVertex out{{0, 0, 0, 0}, {255, 0, 0, 0}};
        if (sum <= 1e-6f) return out;
        int left = 255;
        for (int k = 0; k < 4; k++) {
            out.joints[k] = j[k] < remap.size() ? remap[j[k]] : 0;
            out.weights[k] = uint8_t(w[k] / sum * 255.0f);
            left -= out.weights[k];
        }
        out.weights[std::max_element(w, w + 4) - w] += uint8_t(left);
        return out;
    }

    // Flat shaded meshes duplicate vertices per face. Averaging normals per position keeps the
    // outline hull closed.
    static void compute_smooth_normals(MeshData* m) {
        using Key = std::tuple<int, int, int>;
        const auto key = [](const glm::vec3& p) {
            return Key{int(std::lround(p.x * 1000.0f)), int(std::lround(p.y * 1000.0f)), int(std::lround(p.z * 1000.0f))};
        };
        std::map<Key, std::vector<glm::vec3>> normals;
        for (uint32_t i = 0; i < m->vcount; i++) {
            std::vector<glm::vec3>& list = normals[key(m->verts[i].pos)];
            bool seen = false;
            for (const glm::vec3& n : list) seen = seen || glm::dot(n, m->verts[i].normal) > 0.99f;
            if (!seen) list.push_back(m->verts[i].normal);
        }
        for (uint32_t i = 0; i < m->vcount; i++) {
            glm::vec3 sum(0.0f);
            for (const glm::vec3& n : normals[key(m->verts[i].pos)]) sum += n;
            m->verts[i].smooth = glm::length(sum) > 1e-4f ? glm::normalize(sum) : m->verts[i].normal;
        }
    }

    bool model_load(MeshData* out, const char* path) {
        *out = {};

        cgltf_options opts {};
        cgltf_data* data = nullptr;

        if (cgltf_parse_file(&opts, path, &data) != cgltf_result_success) {
            SDL_Log("CGLTF: Could not parse %s", path);
            return false;
        }
        if (cgltf_load_buffers(&opts, data, path) != cgltf_result_success) {
            SDL_Log("CGLTF: Could not load buffers for %s", path);
            cgltf_free(data);
            return false;
        }

        // count and alloc memory (pass 1)
        size_t vtotal = 0, itotal = 0;
        for (size_t n = 0; n < data->nodes_count; ++n) {
            const cgltf_mesh* mesh = data->nodes[n].mesh;
            if (!mesh) continue;

            for (size_t p = 0; p < mesh->primitives_count; ++p) {
                const cgltf_primitive* prim = &mesh->primitives[p];
                if (!primitve_usable(prim)) continue;
                vtotal += find_attr(prim, cgltf_attribute_type_position)->count;
                itotal += primitive_index_count(prim);
            }
        }

        if (vtotal == 0 || itotal == 0) {
            SDL_Log("CGLTF: %s has no triangle geometry", path);
            cgltf_free(data);
            return false;
        }

        out->verts = static_cast<pipelines::Vertex*>(SDL_malloc(vtotal * sizeof(pipelines::Vertex)));
        out->idx = static_cast<uint32_t*>(SDL_malloc(itotal * sizeof(uint32_t)));
        out->vcount = 0;
        out->icount = 0;

        // The first skin bends the whole model; parts without weights hang on the joint 0.
        std::vector<uint8_t> remap;
        if (data->skins_count > 0) {
            out->skeleton = std::make_unique<anim::Skeleton>();
            if (anim::skeleton_from_gltf(data, &data->skins[0], out->skeleton.get(), &remap)) out->skin.resize(vtotal, {{0, 0, 0, 0}, {255, 0, 0, 0}});
            else out->skeleton.reset();
        }

        // fill data (pass 2)
        bool have_material = false;
        for (size_t n = 0; n < data->nodes_count; ++n) {
            const cgltf_node* node = &data->nodes[n];
            if (!node->mesh) continue;

            float m[16];
            cgltf_node_transform_world(node, m);
            // the joints alone say where a skinned mesh is
            const glm::mat4 world = node->skin && out->skeleton ? glm::mat4(1.0f) : glm::make_mat4(m);
            // Mirrored transform flip winding, fix per triangle
            const bool flip = glm::determinant(glm::mat3(world)) < 0.0f;

            for (size_t p = 0; p < node->mesh->primitives_count; ++p) {
                const cgltf_primitive* prim = &node->mesh->primitives[p];
                if (!primitve_usable(prim)) continue;

                const cgltf_accessor* pos = find_attr(prim, cgltf_attribute_type_position);
                const cgltf_accessor* col = find_attr(prim, cgltf_attribute_type_color);
                const cgltf_accessor* uvs = find_attr(prim, cgltf_attribute_type_texcoord);
                const cgltf_accessor* nrm = find_attr(prim, cgltf_attribute_type_normal);
                const glm::mat3 nmat = glm::transpose(glm::inverse(glm::mat3(world)));

                if (!have_material && prim->material && prim->material->has_pbr_metallic_roughness) {
                    have_material = true;
                    const cgltf_pbr_metallic_roughness& pbr = prim->material->pbr_metallic_roughness;
                    out->material.base_color = glm::vec4(1.0f);
                    out->material.roughness = pbr.roughness_factor;
                    out->material.metallic = pbr.metallic_factor;
                    const cgltf_texture* t = pbr.base_color_texture.texture;
                    const cgltf_image* img = t ? t->image : nullptr;
                    if (img && img->buffer_view) {
                        const uint8_t* src = cgltf_buffer_view_data(img->buffer_view);
                        out->material.image_size = static_cast<uint32_t>(img->buffer_view->size);
                        out->material.image = static_cast<uint8_t*>(SDL_malloc(out->material.image_size));
                        std::memcpy(out->material.image, src, out->material.image_size);
                    } else if (img && img->uri && std::strncmp(img->uri, "data:", 5) != 0) {
                        std::string dir(path);
                        dir.erase(dir.find_last_of('/') == std::string::npos ? 0 : dir.find_last_of('/') + 1);
                        std::string uri(img->uri);
                        cgltf_decode_uri(uri.data());
                        uri.resize(std::strlen(uri.c_str()));
                        std::snprintf(out->material.image_path, sizeof(out->material.image_path), "%s%s", dir.c_str(), uri.c_str());
                    }
                }

                const uint32_t base_vertex = out->vcount;
                const cgltf_accessor* jnt = find_attr(prim, cgltf_attribute_type_joints);
                const cgltf_accessor* wgt = find_attr(prim, cgltf_attribute_type_weights);
                if (out->skeleton && node->skin == &data->skins[0] && jnt && wgt)
                    for (size_t v = 0; v < pos->count; ++v) out->skin[base_vertex + v] = read_skin(jnt, wgt, v, remap);

                // Each primitive's material colour is baked into its vertices, so one mesh can use many
                // flat colours. glTF factors are linear; the swapchain is not sRGB, so convert here.
                glm::vec3 mat_color(1.0f);
                if (prim->material && prim->material->has_pbr_metallic_roughness) {
                    const float* f = prim->material->pbr_metallic_roughness.base_color_factor;
                    for (int k = 0; k < 3; k++)
                        mat_color[k] = f[k] <= 0.0031308f ? f[k] * 12.92f : 1.055f * std::pow(f[k], 1.0f / 2.4f) - 0.055f;
                }

                for (size_t v = 0; v < pos->count; ++v) {
                    float pv[3] {};
                    cgltf_accessor_read_float(pos, v, pv, 3);

                    glm::vec3 color(1.0f);   // vertex colour only; the material factor lives in MaterialData
                    if (col) {
                        float c[4] = {1, 1, 1, 1};
                        cgltf_accessor_read_float(col, v, c, 4);
                        color = glm::vec3(c[0], c[1], c[2]);
                    }

                    glm::vec2 uv(0.0f);
                    if (uvs) {
                        float t[2] = {};
                        cgltf_accessor_read_float(uvs, v, t, 2);
                        uv = glm::vec2(t[0], t[1]);
                    }

                    glm::vec3 n(0,1,0);
                    if (nrm) {
                        float nv[3] = {};
                        cgltf_accessor_read_float(nrm, v, nv, 3);
                        n = glm::normalize(nmat * glm::vec3(nv[0], nv[1], nv[2]));
                    }

                    pipelines::Vertex& dst = out->verts[out->vcount++];
                    dst.pos = glm::vec3(world * glm::vec4(pv[0], pv[1], pv[2], 1.0f));
                    dst.normal = n;
                    dst.color = color * mat_color;
                    dst.uv = uv;
                }

                const size_t icount = primitive_index_count(prim);
                for (size_t i = 0; i < icount; ++i) {
                    size_t src = prim->indices ? cgltf_accessor_read_index(prim->indices, i) : i;
                    out->idx[out->icount++] = base_vertex + static_cast<uint32_t>(src);
                }
                if (flip) {
                    for (size_t i = 0; i + 2 < icount; i += 3) {
                        uint32_t* tri = &out->idx[out->icount - icount + i];
                        uint32_t tmp = tri[1];
                        tri[1] = tri[2];
                        tri[2] = tmp;
                    }
                }
            }
        }

        cgltf_free(data);
        compute_smooth_normals(out);
        return true;
    }

    void model_free(MeshData* mesh) {
        SDL_free(mesh->material.image);
        SDL_free(mesh->verts);
        SDL_free(mesh->idx);
        *mesh = {};
    }

}
