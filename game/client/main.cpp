#include <iterator>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "app.hpp"
#include "lang.hpp"

namespace {
    const char* USAGE =
        "Soviet Rats\n"
        "  --host [contract 1-14]  start hosting at once: the newest playthrough, or the site of a contract, which is not saved\n"
        "  --load <name>           go on with this playthrough\n"
        "  --join <address[:port]> join a host at once\n"
        "  --name <name>\n"
        "  --port <udp port>       default 27015\n"
        "  --no-upnp               do not ask the router to open the port when hosting\n"
        "  --settings <file>       keep the settings there instead of in userData/settings.cfg\n"
        "  --user-data <folder>    use this folder for settings and playthroughs\n"
        "  --lang en|de|fr|ru|ro   language of the interface\n"
        "  --assets <folder>\n"
        "  --land meadow|tundra|steppe|city|bog [--seed n]   with --host or --screenshot: a site in a generated world\n"
        "  --screenshot <file.bmp> [--view menu|yard|site|crane|eyes|cab|seat|haul|truck|cargo|mold|steam|tap|river|hill|dacha|grave|invite|beacon|road|\n"
        "                          map|lot|away|on_the_road|around (these with --land and --seed)|\n"
        "                          bureau|computer|contracts|paper|packing|machines|pool|shop|wide|stairs|rats|tundra|steppe|large|gigantic|order|order2|climb|crash|container|sound|rack|driver|exhaust|smoke|cigarettes|sick|mortar|mud|lamps|cables|plug|canal|drill|settings|game|picture|language|controls|keys|\n"
        "                          signed|inspection|obituary|play|new|load|slot|join]   render a staged scene and quit\n"
        "  --seconds <n>           hidden window, quit after n seconds (automated checks)\n";

    bool exists(const std::string& path) { return SDL_GetPathInfo(path.c_str(), nullptr); }

    // Next to the executable (a packaged build), in the source tree above build/bin, or the working directory.
    std::string find_assets() {
        const char* base = SDL_GetBasePath();
        for (const char* rel : {"assets", "../../assets"}) {
            const std::string path = std::string(base ? base : "") + rel;
            if (exists(path + "/models/rat.glb")) return path;
        }
        return "assets";
    }
}

int main(int argc, char** argv) {
    rats::client::App app;
    rats::client::Options& o = app.options;
    for (int i = 1; i + 1 < argc; i++)               // first, because the other options override what it says
    {
        if (std::strcmp(argv[i], "--settings") == 0) o.settings = argv[i + 1];
        if (std::strcmp(argv[i], "--user-data") == 0) o.user_data = argv[i + 1];
    }
    rats::client::load_settings(&o);
    o.assets = find_assets();
    for (int i = 1; i < argc; i++) {
        const auto is = [&](const char* flag) { return std::strcmp(argv[i], flag) == 0; };
        const auto value = [&]() -> const char* { return i + 1 < argc && argv[i + 1][0] != '-' ? argv[++i] : nullptr; };
        const char* v = nullptr;
        if (is("--host")) {
            o.host = true;
            if ((v = value())) {
                o.level = std::atoi(v) - 1;
                if (!rats::contract_exists(o.level)) o.level = SDL_clamp(o.level, 0, int(rats::contracts().size()) - 1);
            }
        } else if (is("--join") && (v = value())) {
            o.join = true;
            o.address = v;
        } else if (is("--name") && (v = value())) o.name = v;
        else if (is("--port") && (v = value())) o.port = uint16_t(std::atoi(v));
        else if (is("--no-upnp")) o.upnp = false;
        else if (is("--settings") && (v = value())) o.settings = v;
        else if (is("--user-data") && (v = value())) o.user_data = v;
        else if (is("--load") && (v = value())) o.load = v;
        else if (is("--lang") && (v = value())) {
            rats::client::Lang l;
            if (rats::client::language_from(v, &l)) rats::client::set_language(l);
        }
        else if (is("--assets") && (v = value())) o.assets = v;
        else if (is("--screenshot") && (v = value())) o.screenshot = v;
        else if (is("--view") && (v = value())) o.view = v;
        else if (is("--seed") && (v = value())) o.seed = uint32_t(std::strtoul(v, nullptr, 10));
        else if (is("--land") && (v = value())) {
            const char* const lands[] = {"meadow", "tundra", "steppe", "city", "bog"};
            for (int k = 0; k < int(std::size(lands)); k++) if (std::strcmp(v, lands[k]) == 0) o.land = rats::Land(k);
        }
        else if (is("--seconds") && (v = value())) o.seconds = float(std::atof(v));
        else {
            std::fputs(USAGE, stdout);
            return is("--help") ? 0 : 1;
        }
    }
    rats::set_assets(o.assets);
    // the first generated contract from this seed on that is in the land asked for
    const auto look_for = [&](rats::Land land, bool away) {
        for (uint32_t board = 1 + o.seed * 997u;; board++) {
            const int id = rats::offer(board, rats::Category::Medium, 1);
            const rats::Contract& c = rats::contract_at(id);
            if (c.land == land && c.world->away == away) return id;
        }
    };
    if (o.land != rats::Land::Count) o.level = look_for(o.land, o.seed % 2 == 0);
    if (o.staged()) {
        const struct { const char* view; int level; } levels[] = {
            {"dacha", 4}, {"bureau", rats::BUREAU}, {"computer", rats::BUREAU}, {"contracts", rats::BUREAU}, {"paper", rats::BUREAU}, {"packing", rats::BUREAU}, {"machines", rats::BUREAU},
            {"pool", rats::BUREAU}, {"shop", rats::BUREAU}, {"signed", rats::BUREAU}, {"wide", 13}, {"stairs", 16},
            {"tundra", 8}, {"steppe", 11}, {"large", 10}, {"climb", 10}, {"crash", 10}, {"lamps", 15}, {"cables", 15}, {"plug", 15}, {"canal", 15}, {"drill", 15},
            {"gigantic", rats::offer(5, rats::Category::Gigantic, 3)}, {"order", rats::offer(5, rats::Category::Large, 2)}, {"order2", rats::offer(5, rats::Category::Medium, 3)}};
        o.level = 2;
        for (const auto& l : levels) if (o.view == l.view) o.level = l.level;
        // WLD-08: any world: from above, its parking lot, its site, from the road between them
        if (o.view == "map" || o.view == "lot" || o.view == "away" || o.view == "on_the_road" || o.view == "around")
            o.level = look_for(o.land == rats::Land::Count ? rats::Land::Meadow : o.land, o.view == "map" || o.view == "around" ? o.seed % 2 == 0 : true);
    }

    spaghetti::engine::Engine engine{};
    if (!spaghetti::engine::engine_create(&engine, "Soviet Rats", o.hidden())) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Soviet Rats",
                                 "Could not start the graphics device. A Vulkan capable graphics driver is required.", nullptr);
        return 1;
    }
    const spaghetti::engine::GameHooks hooks = rats::client::app_hooks(&app);
    const int rc = spaghetti::engine::engine_run(&engine, &hooks);
    spaghetti::engine::engine_destroy(&engine);
    return rc;
}
