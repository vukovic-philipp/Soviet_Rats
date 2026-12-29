#pragma once
// SAV: a playthrough as text. No files here, the client decides where the text goes.
#include <string>
#include <string_view>

#include "sim.hpp"

namespace rats {
    // What is known about a playthrough besides the game state.
    struct Playthrough {
        std::string name;
        int64_t saved = 0;          // seconds since 1970
        double played = 0.0;        // seconds
    };

    // For the list in the menu: enough to tell playthroughs apart.
    struct SaveSummary {
        Playthrough info;
        int level = BUREAU;
        int placed = 0;             // slots filled at the site
        Ledger ledger;
    };

    std::string save_write(const Sim& sim, const Playthrough& info);
    bool save_peek(std::string_view text, SaveSummary* out);       // false: damaged, or from a newer version
    // Creates the simulation as it was, without rats. On failure *sim stays empty.
    bool save_read(Sim* sim, std::string_view text, Playthrough* info);
}
