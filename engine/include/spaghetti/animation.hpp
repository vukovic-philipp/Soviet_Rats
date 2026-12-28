#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// Skeletal animation: skeletons and clips from glTF files, sampling, blending and cross-fading. Pure CPU code without
// a window or GPU. The result, one matrix per joint, goes to Renderable::joints; the vertex shader does the rest.
namespace spaghetti::anim {
    struct Transform {
        glm::vec3 pos{0.0f};
        glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
        glm::vec3 scale{1.0f};
    };

    constexpr int MAX_JOINTS = 128;

    struct Joint {
        std::string name;
        int parent = -1;                // always smaller than the joint's own index
        Transform rest;                 // relative to the parent
        glm::mat4 inverse_bind{1.0f};   // model space at rest -> joint space
    };

    enum class Path : uint8_t { Position, Rotation, Scale };

    // One property of one joint over time. Rotations are quaternions stored x, y, z, w.
    struct Channel {
        int joint = 0;
        Path path = Path::Rotation;
        bool step = false;              // jumps from key to key instead of blending
        std::vector<float> times;       // ascending
        std::vector<glm::vec4> values;
    };

    struct Clip {
        std::string name;
        float duration = 0.0f;
        std::vector<Channel> channels;  // joints without one keep their rest transform
    };

    struct Skeleton {
        std::vector<Joint> joints;      // parents first
        std::vector<Clip> clips;
    };

    using Pose = std::vector<Transform>;        // one per joint, relative to its parent
    using Matrices = std::vector<glm::mat4>;    // one per joint, model space

    // The first skin of a glTF file with all its animations. False (and a log line) if there is none.
    bool skeleton_load(Skeleton* out, const char* path);
    int find_joint(const Skeleton& s, const char* name);    // -1 if unknown
    int find_clip(const Skeleton& s, const char* name);

    void pose_rest(const Skeleton& s, Pose* out);
    // looped: time runs in circles, forwards or backwards; else the clip stops at its ends. An unknown clip gives the rest pose.
    void pose_sample(const Skeleton& s, int clip, float time, bool looped, Pose* out);
    // Moves `into` towards `other`. weight 0..1; mask (optional) scales it for every joint.
    void pose_blend(Pose* into, const Pose& other, float weight, const std::vector<float>* mask = nullptr);
    // 1 for a joint and everything below it, 0 for the others.
    std::vector<float> mask_below(const Skeleton& s, const char* joint);

    // Where every joint is, in model space.
    void pose_to_model(const Skeleton& s, const Pose& pose, Matrices* out);
    // What the renderer wants: moves a vertex from where it is at rest to where the pose puts it.
    void pose_to_skin(const Skeleton& s, const Pose& pose, Matrices* out);

    // Plays one clip at a time and fades from the old one to the new one.
    struct Animator {
        int clip = -1, old_clip = -1;
        float time = 0.0f, old_time = 0.0f;
        bool looped = true, old_looped = true;
        float fade = 0.0f, fade_length = 0.0f;      // seconds still to go, and from the start
    };
    void animator_play(Animator* a, int clip, float fade_seconds, bool looped = true);     // no effect if it already plays
    void animator_advance(Animator* a, float dt);
    void animator_pose(const Animator& a, const Skeleton& s, Pose* out);
}
