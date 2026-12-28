// BUR: the container where contracts are signed. Rats walk around in it; one of them works the computer.
#include <algorithm>

#include "sim_internal.hpp"

namespace rats::detail {
    using namespace tune;

    namespace {
        // Moves the cursor: through the contracts of a category, or to the first one of the next category.
        void browse(Desk& d, int up_down, int left_right) {
            Category category = contracts()[d.contract].category;
            if (left_right) {
                const int n = int(Category::Count);
                category = Category((int(category) + left_right + n) % n);
                d.contract = uint8_t(contracts_in(category).front());
                return;
            }
            const std::vector<int> list = contracts_in(category);
            const int at = int(std::find(list.begin(), list.end(), int(d.contract)) - list.begin()), n = int(list.size());
            d.contract = uint8_t(list[size_t((at + up_down + n) % n)]);
        }

        int direction(float axis) { return axis > 0.5f ? 1 : axis < -0.5f ? -1 : 0; }
    }

    void desk_operate(Sim* sim, int player, const PlayerInput& in, const bool* pressed) {
        Desk& d = sim->state.desk;
        PlayerRuntime& rt = sim->players[player];
        const int x = direction(in.move_x), y = direction(in.move_y);
        const int step_x = x != rt.nav_x ? x : 0, step_y = y != rt.nav_y ? y : 0;      // once per push of the stick
        rt.nav_x = x;
        rt.nav_y = y;
        if (d.signing > 0.0f) return;

        if (pressed[PressThrow]) {
            if (d.paper) d.paper = false;
            else d.user = NOBODY;
            emit(sim, Sound::Click, BUREAU_SCREEN);
        } else if (pressed[PressUse] || pressed[PressGrab]) {
            if (d.paper) {
                d.signing = SIGN_SECONDS;                      // BUR-04
                emit(sim, Sound::Tamp, BUREAU_SCREEN);
                emit(sim, Sound::Ding, BUREAU_SCREEN);
            } else {
                d.paper = true;
                emit(sim, Sound::Grab, BUREAU_SCREEN);
            }
        } else if (!d.paper && (step_x || step_y)) {
            browse(d, -step_y, step_x);
            emit(sim, Sound::Click, BUREAU_SCREEN);
        }
    }

    void desk_sit(Sim* sim, int player) {
        Desk& d = sim->state.desk;
        if (d.user != NOBODY) return;
        d.user = uint8_t(player);
        d.paper = false;
        sim_teleport_player(sim, player, BUREAU_STOOL + glm::vec3(0, 0.33f + RAT_FEET, 0), sim->state.players[player].yaw);
        sim->players[player].nav_x = sim->players[player].nav_y = 0;
        emit(sim, Sound::Click, BUREAU_SCREEN);
    }

    // Returns the level to load now, or NO_LEVEL.
    int bureau_tick(Sim* sim) {
        Desk& d = sim->state.desk;
        if (d.signing <= 0.0f) return NO_LEVEL;
        d.signing -= DT;
        return d.signing <= 0.0f ? int(d.contract) : NO_LEVEL;
    }
}
