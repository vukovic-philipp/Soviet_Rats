#pragma once
// Shared between sim.cpp and vehicles.cpp only.
#include "sim.hpp"

namespace rats::detail {
    constexpr float DT = physics::DPTS;

    void emit(Sim* sim, Sound sound, glm::vec3 pos);
    void release(Sim* sim, int player, bool thrown);
    bool try_snap(Sim* sim, Prop& prop);
    void set_content(Sim* sim, Prop& prop, Content c, float quality);
    int  count_kind(const Sim* sim, Kind k);
    void kill(Sim* sim, int player, Death cause);
    void knock(Sim* sim, int player);
    glm::vec3 clamp_length(glm::vec3 v, float limit);

    // mixers: the station and the truck's drum work alike
    bool mixer_add(Sim* sim, Mixer& m, int capacity, Kind kind, glm::vec3 at);       // one ingredient; false if refused
    bool mixer_take(Sim* sim, Mixer& m, int capacity, Prop& prop, glm::vec3 at, bool* consumed);
    void mixer_turn(Sim* sim, Mixer& m, float speed, glm::vec3 at);
    void mixer_pour(Sim* sim, Mixer& m, glm::vec3 at);                               // one bucket's worth leaves
    bool mold_pour(Sim* sim, int mold, float quality);

    // --- vehicles.cpp -----------------------------------------------------------------------------
    Hoist& hoist_of(Sim* sim, int hoist);                // 0 = gantry, 1 = mobile crane
    void hoist_toggle(Sim* sim, int hoist);              // hook up whatever is near, or let go
    void hoist_detach(Sim* sim, int hoist);
    void hoists_before_step(Sim* sim);
    void hoists_after_step(Sim* sim);
    void vehicles_create(Sim* sim);
    void vehicles_destroy(Sim* sim);
    void vehicle_enter(Sim* sim, int player, int vehicle);
    void vehicle_leave(Sim* sim, int player);
    void vehicle_home(Sim* sim, int vehicle);
    void vehicle_operate(Sim* sim, int player, const PlayerInput& in, const bool* pressed);
    void vehicles_before_step(Sim* sim);
    void vehicles_after_step(Sim* sim);
}
