// Skeletons, clips, blending: no window needed. The last test reads the game's own rat (MOV-09).
#include "test.hpp"
#include <spaghetti/animation.hpp>

#include <cmath>
#include <glm/gtc/constants.hpp>

using namespace spaghetti::anim;

namespace {
    bool near(glm::vec3 a, glm::vec3 b, float eps = 1e-3f) { return glm::length(a - b) < eps; }

    // An arm along +X: shoulder at 0, elbow at 1. The clip turns the elbow a quarter about Z in one second.
    Skeleton arm() {
        Skeleton s;
        Joint shoulder, elbow;
        shoulder.name = "shoulder";
        elbow.name = "elbow";
        elbow.parent = 0;
        elbow.rest.pos = {1, 0, 0};
        elbow.inverse_bind[3] = glm::vec4(-1, 0, 0, 1);
        s.joints = {shoulder, elbow};
        Clip bend;
        bend.name = "bend";
        bend.duration = 1.0f;
        const float half = glm::quarter_pi<float>();
        bend.channels.push_back({1, Path::Rotation, false, {0.0f, 1.0f}, {{0, 0, 0, 1}, {0, 0, std::sin(half), std::cos(half)}}});
        Clip hop;
        hop.name = "hop";
        hop.duration = 1.0f;
        hop.channels.push_back({0, Path::Position, true, {0.0f, 0.5f}, {{0, 0, 0, 0}, {0, 2, 0, 0}}});
        s.clips = {bend, hop};
        return s;
    }

    // Where the skin puts a point that is at `p` at rest and belongs to one joint.
    glm::vec3 skinned(const Skeleton& s, const Pose& pose, int joint, glm::vec3 p) {
        Matrices m;
        pose_to_skin(s, pose, &m);
        return glm::vec3(m[size_t(joint)] * glm::vec4(p, 1));
    }

    void test_sampling() {
        const Skeleton s = arm();
        Pose p;
        pose_rest(s, &p);
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {2, 0, 0}));            // at rest nothing moves
        pose_sample(s, 0, 1.0f, false, &p);
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1, 1, 0}));
        pose_sample(s, 0, 9.0f, false, &p);                             // stops at the end
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1, 1, 0}));
        const float r = std::sqrt(0.5f);
        pose_sample(s, 0, 0.5f, false, &p);
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1 + r, r, 0}));
        pose_sample(s, 0, 3.5f, true, &p);                              // runs in circles
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1 + r, r, 0}));
        pose_sample(s, 0, -0.5f, true, &p);                             // backwards too
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1 + r, r, 0}));
        pose_sample(s, 1, 0.49f, false, &p);                            // steps do not blend
        CHECK(near(p[0].pos, {0, 0, 0}));
        pose_sample(s, 1, 0.51f, false, &p);
        CHECK(near(p[0].pos, {0, 2, 0}));
        pose_sample(s, 77, 0.5f, true, &p);
        CHECK(p.size() == 2 && near(p[1].pos, {1, 0, 0}));
    }

    void test_blending() {
        const Skeleton s = arm();
        CHECK(find_joint(s, "elbow") == 1 && find_joint(s, "knee") == -1 && find_clip(s, "hop") == 1 && find_clip(s, "") == -1);
        Pose rest, bent;
        pose_rest(s, &rest);
        pose_sample(s, 0, 1.0f, false, &bent);
        Pose p = rest;
        pose_blend(&p, bent, 0.5f);
        const float r = std::sqrt(0.5f);
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1 + r, r, 0}));
        p = rest;
        const std::vector<float> elbow = mask_below(s, "elbow"), all = mask_below(s, "shoulder"), none(2, 0.0f);
        CHECK(elbow[0] == 0.0f && elbow[1] == 1.0f && all[0] == 1.0f && all[1] == 1.0f);
        pose_blend(&p, bent, 1.0f, &none);
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {2, 0, 0}));
        pose_blend(&p, bent, 1.0f, &elbow);
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1, 1, 0}));
    }

    void test_animator() {
        const Skeleton s = arm();
        Animator a;
        Pose p;
        animator_pose(a, s, &p);                                        // nothing plays: the rest pose
        CHECK(near(p[1].pos, {1, 0, 0}));
        animator_play(&a, 0, 0.2f, false);
        animator_advance(&a, 1.0f);
        animator_pose(a, s, &p);
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1, 1, 0}));
        animator_play(&a, 0, 0.2f, false);                              // the same clip does not start over
        CHECK(a.time == 1.0f);
        animator_play(&a, 1, 0.2f);
        animator_pose(a, s, &p);                                        // the fade begins where the old clip was
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {1, 1, 0}));
        animator_advance(&a, 0.1f);
        animator_pose(a, s, &p);
        const glm::vec3 middle = skinned(s, p, 1, {2, 0, 0});
        CHECK(middle.x > 1.1f && middle.y > 0.1f && middle.y < 0.9f);
        animator_advance(&a, 0.11f);
        animator_pose(a, s, &p);
        CHECK(near(skinned(s, p, 1, {2, 0, 0}), {2, 0, 0}));
    }

    void test_the_rat() {
        Skeleton s;
        CHECK(!skeleton_load(&s, RATS_ASSETS "/models/rat_hat.glb"));   // no skin in there
        CHECK(skeleton_load(&s, RATS_ASSETS "/models/rat.glb"));
        CHECK(s.joints.size() == 21);
        for (size_t i = 0; i < s.joints.size(); i++) CHECK(s.joints[i].parent < int(i));
        for (const char* clip : {"idle", "walk", "run", "air", "carry", "work", "sit", "lie", "cheer"}) {
            const int c = find_clip(s, clip);
            CHECK(c >= 0);
            if (c < 0) continue;
            // loops close, and no joint flies away
            Pose a, b;
            Matrices m, n;
            pose_sample(s, c, 0.0f, false, &a);
            pose_sample(s, c, s.clips[size_t(c)].duration, false, &b);
            pose_to_model(s, a, &m);
            pose_to_model(s, b, &n);
            for (size_t j = 0; j < m.size(); j++) CHECK(near(glm::vec3(m[j][3]), glm::vec3(n[j][3]), 0.01f));
            for (int k = 0; k < 20; k++) {
                pose_sample(s, c, s.clips[size_t(c)].duration * float(k) / 20.0f, true, &a);
                pose_to_model(s, a, &m);
                for (const glm::mat4& j : m) CHECK(glm::length(glm::vec3(j[3])) < 1.6f);
            }
        }
        // the rest pose leaves the skin alone
        Pose rest;
        Matrices skin;
        pose_rest(s, &rest);
        pose_to_skin(s, rest, &skin);
        for (const glm::mat4& j : skin) CHECK(near(glm::vec3(j * glm::vec4(0.3f, 0.5f, -0.2f, 1)), {0.3f, 0.5f, -0.2f}));
        // walking swings the legs against each other
        Pose walk;
        Matrices m;
        const int c = find_clip(s, "walk");
        pose_sample(s, c, s.clips[size_t(c)].duration * 0.25f, true, &walk);
        pose_to_model(s, walk, &m);
        const float left = m[size_t(find_joint(s, "foot.L"))][3].z, right = m[size_t(find_joint(s, "foot.R"))][3].z;
        CHECK(std::fabs(left - right) > 0.1f);
    }
}

int main() {
    test_sampling();
    test_blending();
    test_animator();
    test_the_rat();
    return TEST_RESULT();
}
