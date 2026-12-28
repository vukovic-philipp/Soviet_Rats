#include "animation_gltf.hpp"

#include <algorithm>
#include <cmath>

#include <SDL3/SDL_log.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace spaghetti::anim {
    namespace {
        glm::mat4 matrix(const Transform& t) {
            return glm::translate(glm::mat4(1.0f), t.pos) * glm::mat4_cast(t.rot) * glm::scale(glm::mat4(1.0f), t.scale);
        }

        Transform transform_of(const glm::mat4& m) {
            Transform t;
            t.pos = glm::vec3(m[3]);
            glm::mat3 r(m);
            for (int k = 0; k < 3; k++) {
                t.scale[k] = glm::length(r[k]);
                r[k] = t.scale[k] > 1e-8f ? r[k] / t.scale[k] : glm::vec3(k == 0, k == 1, k == 2);
            }
            if (glm::determinant(r) < 0.0f) { t.scale.x = -t.scale.x; r[0] = -r[0]; }
            t.rot = glm::normalize(glm::quat_cast(r));
            return t;
        }

        Transform rest_of(const cgltf_node* n) {
            float m[16];
            cgltf_node_transform_local(n, m);
            return transform_of(glm::make_mat4(m));
        }

        glm::quat quat_of(glm::vec4 v) { return glm::quat(v.w, v.x, v.y, v.z); }

        // The shorter way round.
        glm::quat mix_rotation(glm::quat a, glm::quat b, float t) { return glm::normalize(glm::slerp(a, b, t)); }

        void apply(const Channel& c, float time, Transform* t) {
            const size_t next = size_t(std::upper_bound(c.times.begin(), c.times.end(), time) - c.times.begin());
            const size_t a = next ? next - 1 : 0, b = std::min(next, c.times.size() - 1);
            const float span = c.times[b] - c.times[a];
            const float f = c.step || span <= 0.0f ? 0.0f : glm::clamp((time - c.times[a]) / span, 0.0f, 1.0f);
            switch (c.path) {
                case Path::Position: t->pos = glm::vec3(glm::mix(c.values[a], c.values[b], f)); break;
                case Path::Scale: t->scale = glm::vec3(glm::mix(c.values[a], c.values[b], f)); break;
                case Path::Rotation: t->rot = mix_rotation(quat_of(c.values[a]), quat_of(c.values[b]), f); break;
            }
        }
    }

    bool skeleton_from_gltf(const cgltf_data* data, const cgltf_skin* skin, Skeleton* out, std::vector<uint8_t>* remap) {
        *out = {};
        const size_t count = skin->joints_count;
        if (count == 0 || count > size_t(MAX_JOINTS)) {
            SDL_Log("skeleton: %d joints, 1 to %d are possible", int(count), MAX_JOINTS);
            return false;
        }
        const auto index_in_skin = [&](const cgltf_node* n) {
            for (size_t i = 0; i < count; i++) if (skin->joints[i] == n) return int(i);
            return -1;
        };
        // glTF does not promise an order: take every joint whose parent has been taken
        std::vector<int> ours(count, -1);
        while (out->joints.size() < count) {
            const size_t before = out->joints.size();
            for (size_t i = 0; i < count; i++) {
                if (ours[i] >= 0) continue;
                const cgltf_node* node = skin->joints[i];
                const int parent = node->parent ? index_in_skin(node->parent) : -1;
                if (parent >= 0 && ours[size_t(parent)] < 0) continue;
                Joint j;
                j.name = node->name ? node->name : "";
                j.parent = parent >= 0 ? ours[size_t(parent)] : -1;
                j.rest = rest_of(node);
                if (skin->inverse_bind_matrices) {
                    float m[16];
                    if (cgltf_accessor_read_float(skin->inverse_bind_matrices, i, m, 16)) j.inverse_bind = glm::make_mat4(m);
                }
                ours[i] = int(out->joints.size());
                out->joints.push_back(std::move(j));
            }
            if (out->joints.size() == before) { SDL_Log("skeleton: joints form a circle"); return false; }
        }
        remap->resize(count);
        for (size_t i = 0; i < count; i++) (*remap)[i] = uint8_t(ours[i]);

        for (size_t a = 0; a < data->animations_count; a++) {
            const cgltf_animation& from = data->animations[a];
            Clip clip;
            clip.name = from.name ? from.name : "";
            for (size_t c = 0; c < from.channels_count; c++) {
                const cgltf_animation_channel& ch = from.channels[c];
                const int joint = ch.target_node ? index_in_skin(ch.target_node) : -1;
                if (joint < 0 || !ch.sampler) continue;
                Channel to;
                to.joint = ours[size_t(joint)];
                if (ch.target_path == cgltf_animation_path_type_translation) to.path = Path::Position;
                else if (ch.target_path == cgltf_animation_path_type_rotation) to.path = Path::Rotation;
                else if (ch.target_path == cgltf_animation_path_type_scale) to.path = Path::Scale;
                else continue;
                to.step = ch.sampler->interpolation == cgltf_interpolation_type_step;
                // cubic splines store tangent, value, tangent: straight lines between the values are close enough
                const bool cubic = ch.sampler->interpolation == cgltf_interpolation_type_cubic_spline;
                const size_t keys = ch.sampler->input->count, width = to.path == Path::Rotation ? 4 : 3;
                if (keys == 0 || ch.sampler->output->count < keys * (cubic ? 3 : 1)) continue;
                for (size_t k = 0; k < keys; k++) {
                    float t = 0.0f, v[4] = {0, 0, 0, 1};
                    cgltf_accessor_read_float(ch.sampler->input, k, &t, 1);
                    cgltf_accessor_read_float(ch.sampler->output, cubic ? k * 3 + 1 : k, v, width);
                    to.times.push_back(t);
                    to.values.push_back({v[0], v[1], v[2], v[3]});
                }
                clip.duration = std::max(clip.duration, to.times.back());
                clip.channels.push_back(std::move(to));
            }
            if (!clip.channels.empty()) out->clips.push_back(std::move(clip));
        }
        return true;
    }

    bool skeleton_load(Skeleton* out, const char* path) {
        *out = {};
        cgltf_options options{};
        cgltf_data* data = nullptr;
        if (cgltf_parse_file(&options, path, &data) != cgltf_result_success) { SDL_Log("skeleton: could not parse %s", path); return false; }
        std::vector<uint8_t> remap;
        const bool ok = cgltf_load_buffers(&options, data, path) == cgltf_result_success && data->skins_count > 0
                        && skeleton_from_gltf(data, &data->skins[0], out, &remap);
        if (!ok) SDL_Log("skeleton: %s has no usable skin", path);
        cgltf_free(data);
        return ok;
    }

    int find_joint(const Skeleton& s, const char* name) {
        for (size_t i = 0; i < s.joints.size(); i++) if (s.joints[i].name == name) return int(i);
        return -1;
    }
    int find_clip(const Skeleton& s, const char* name) {
        for (size_t i = 0; i < s.clips.size(); i++) if (s.clips[i].name == name) return int(i);
        return -1;
    }

    void pose_rest(const Skeleton& s, Pose* out) {
        out->resize(s.joints.size());
        for (size_t i = 0; i < s.joints.size(); i++) (*out)[i] = s.joints[i].rest;
    }

    void pose_sample(const Skeleton& s, int clip, float time, bool looped, Pose* out) {
        pose_rest(s, out);
        if (clip < 0 || clip >= int(s.clips.size())) return;
        const Clip& c = s.clips[size_t(clip)];
        if (looped && c.duration > 0.0f) {
            time = std::fmod(time, c.duration);
            if (time < 0.0f) time += c.duration;
        }
        for (const Channel& ch : c.channels) apply(ch, time, &(*out)[size_t(ch.joint)]);
    }

    void pose_blend(Pose* into, const Pose& other, float weight, const std::vector<float>* mask) {
        const size_t n = std::min(into->size(), other.size());
        for (size_t i = 0; i < n; i++) {
            const float w = glm::clamp(weight * (mask && i < mask->size() ? (*mask)[i] : mask ? 0.0f : 1.0f), 0.0f, 1.0f);
            if (w <= 0.0f) continue;
            Transform& t = (*into)[i];
            t.pos = glm::mix(t.pos, other[i].pos, w);
            t.rot = mix_rotation(t.rot, other[i].rot, w);
            t.scale = glm::mix(t.scale, other[i].scale, w);
        }
    }

    std::vector<float> mask_below(const Skeleton& s, const char* joint) {
        std::vector<float> out(s.joints.size(), 0.0f);
        const int top = find_joint(s, joint);
        for (size_t i = 0; i < out.size(); i++) {
            const int parent = s.joints[i].parent;
            if (int(i) == top || (parent >= 0 && out[size_t(parent)] > 0.0f)) out[i] = 1.0f;
        }
        return out;
    }

    void pose_to_model(const Skeleton& s, const Pose& pose, Matrices* out) {
        out->resize(s.joints.size());
        for (size_t i = 0; i < s.joints.size(); i++) {
            const glm::mat4 local = matrix(i < pose.size() ? pose[i] : s.joints[i].rest);
            const int parent = s.joints[i].parent;
            (*out)[i] = parent >= 0 ? (*out)[size_t(parent)] * local : local;
        }
    }

    void pose_to_skin(const Skeleton& s, const Pose& pose, Matrices* out) {
        pose_to_model(s, pose, out);
        for (size_t i = 0; i < s.joints.size(); i++) (*out)[i] = (*out)[i] * s.joints[i].inverse_bind;
    }

    void animator_play(Animator* a, int clip, float fade_seconds, bool looped) {
        if (clip == a->clip) return;
        const bool fresh = a->clip < 0;
        a->old_clip = a->clip;
        a->old_time = a->time;
        a->old_looped = a->looped;
        a->clip = clip;
        a->time = 0.0f;
        a->looped = looped;
        a->fade = a->fade_length = fresh ? 0.0f : std::max(0.0f, fade_seconds);
    }

    void animator_advance(Animator* a, float dt) {
        a->time += dt;
        a->old_time += dt;
        a->fade = std::max(0.0f, a->fade - dt);
    }

    void animator_pose(const Animator& a, const Skeleton& s, Pose* out) {
        pose_sample(s, a.clip, a.time, a.looped, out);
        if (a.fade <= 0.0f || a.fade_length <= 0.0f) return;
        Pose old;
        pose_sample(s, a.old_clip, a.old_time, a.old_looped, &old);
        const float x = a.fade / a.fade_length;
        pose_blend(out, old, x * x * (3.0f - 2.0f * x));
    }
}
