#pragma once
// Shared between the files of the simulation only.
#include "sim.hpp"

namespace rats::detail {
    constexpr float DT = physics::DPTS;

    void emit(Sim* sim, Sound sound, glm::vec3 pos);
    void release(Sim* sim, int player, bool thrown);
    void grab(Sim* sim, int player, uint16_t id, glm::vec3 grip);
    bool try_snap(Sim* sim, Prop& prop);
    void set_content(Sim* sim, Prop& prop, Content c, float quality);
    int  count_kind(const Sim* sim, Kind k);
    void kill(Sim* sim, int player, Death cause);
    void knock(Sim* sim, int player);
    glm::vec3 clamp_length(glm::vec3 v, float limit);
    void rebuild_body(Sim* sim, Prop& prop);
    void add_prop(Sim* sim, const Prop& prop, glm::vec3 home);      // with the id it already has
    bool hang(Sim* sim, Prop& prop, float reach);                   // a trowel on a free hook of the rack
    bool level_open(Sim* sim, int level);                           // builds the world of a level with state.loadout in it
    inline float ground_at(const Sim* sim, float x, float z) { return ground_height(world_of(sim->state), x, z); }

    // --- bureau.cpp -------------------------------------------------------------------------------
    constexpr int NO_LEVEL = -2;
    void desk_sit(Sim* sim, int player);
    void desk_operate(Sim* sim, int player, const PlayerInput& in, const bool* pressed);
    int  bureau_tick(Sim* sim);

    // --- damage.cpp -------------------------------------------------------------------------------
    void damage(Sim* sim);                               // things that ran into the building this step
    void collapse(Sim* sim);                             // parts without support

    // --- mortar.cpp -------------------------------------------------------------------------------
    void tub_fill(Sim* sim);                             // a new tub, full of mortar
    bool tub_take(Sim* sim, Prop& prop, bool* consumed); // an ingredient over the tub
    void scoop(Sim* sim, int player);
    bool fling(Sim* sim, int player);                    // false: there is nothing on the trowel
    void splash(Sim* sim, glm::vec3 at);                 // fills the joints around it
    void mortar_tick(Sim* sim);

    // --- power.cpp --------------------------------------------------------------------------------
    void cable_take(Sim* sim, int player, int from);     // a new cable from the drum or from a lamp, its plug in the paws
    void cable_use(Sim* sim, int player, int end);       // plugs the held one in, or winds it up if that makes no sense
    void cable_pin(Sim* sim, int player);                // the held one to the wall under the crosshair
    void cable_unpin(Sim* sim, int player);
    void cable_unplug(Sim* sim, int player, int lamp);
    void cable_feed(Sim* sim, int player, int canal);    // through it, or back out of it
    bool drill_run(Sim* sim, int player);                // false: not into anything
    void power_switch(Sim* sim);
    bool cable_pull(const Sim* sim, const Prop& plug, glm::vec3* anchor, float* length);     // false: slack
    void power_tick(Sim* sim);

    bool mixer_add(Sim* sim, Mixer& m, int capacity, Kind kind, glm::vec3 at);       // one ingredient; false if refused
    void mixer_place(Sim* sim);                          // PRD-17: a new small one, empty
    bool mixer_take(Sim* sim, Mixer& m, int capacity, Prop& prop, glm::vec3 at, bool* consumed);
    void mixer_turn(Sim* sim, Mixer& m, float speed, glm::vec3 at);
    void mixer_pour(Sim* sim, Mixer& m, glm::vec3 at);                               // one bucket's worth leaves
    bool mold_pour(Sim* sim, int mold, float quality);

    // --- vehicles.cpp -----------------------------------------------------------------------------
    // `crane`: its index in GameState::vehicles
    void hoist_toggle(Sim* sim, int crane);              // hook up whatever is near, or let go
    void hoist_detach(Sim* sim, int crane);
    void hoist_rest(Sim* sim, int crane);
    void hoist_before_step(Sim* sim, int crane);
    void hoist_after_step(Sim* sim, int crane);
    int  crane_holding(const Sim* sim, uint16_t prop);   // or -1
    void vehicles_create(Sim* sim);
    void vehicles_destroy(Sim* sim);
    void vehicle_enter(Sim* sim, int player, int vehicle);
    void vehicle_leave(Sim* sim, int player);
    void vehicle_home(Sim* sim, int vehicle);
    void vehicle_operate(Sim* sim, int player, const PlayerInput& in, const bool* pressed);
    void vehicles_before_step(Sim* sim);
    void vehicles_after_step(Sim* sim);
}
