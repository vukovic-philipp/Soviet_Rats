#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "app.hpp"
#include "lang.hpp"

namespace {
    const char* USAGE =
        "Soviet Rats\n"
        "  --host [contract 1-13]  start hosting at once: in the bureau, or on the site of a contract\n"
        "  --join <address[:port]> join a host at once\n"
        "  --name <name>\n"
        "  --port <udp port>       default 27015\n"
        "  --no-upnp               do not ask the router to open the port when hosting\n"
        "  --settings <file>       keep name, address and all settings there\n"
        "  --lang en|de|fr|ru|ro   language of the interface\n"
        "  --assets <folder>\n"
        "  --screenshot <file.bmp> [--view menu|yard|site|crane|eyes|cab|seat|haul|truck|cargo|mold|river|hill|dacha|grave|invite|beacon|road|\n"
        "                          bureau|computer|contracts|paper|packing|pool|shop|wide|rats|tundra|steppe|giant|climb|crash|container|sound|rack|settings|language|controls|\n"
        "                          signed|inspection|obituary]   render a staged scene and quit\n"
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
        if (std::strcmp(argv[i], "--settings") == 0) o.settings = argv[i + 1];
    rats::client::load_settings(&o);
    o.assets = find_assets();
    for (int i = 1; i < argc; i++) {
        const auto is = [&](const char* flag) { return std::strcmp(argv[i], flag) == 0; };
        const auto value = [&]() -> const char* { return i + 1 < argc && argv[i + 1][0] != '-' ? argv[++i] : nullptr; };
        const char* v = nullptr;
        if (is("--host")) {
            o.host = true;
            if ((v = value())) o.level = SDL_clamp(std::atoi(v) - 1, 0, int(rats::contracts().size()) - 1);
        } else if (is("--join") && (v = value())) {
            o.join = true;
            o.address = v;
        } else if (is("--name") && (v = value())) o.name = v;
        else if (is("--port") && (v = value())) o.port = uint16_t(std::atoi(v));
        else if (is("--no-upnp")) o.upnp = false;
        else if (is("--settings") && (v = value())) o.settings = v;
        else if (is("--lang") && (v = value())) {
            rats::client::Lang l;
            if (rats::client::language_from(v, &l)) rats::client::set_language(l);
        }
        else if (is("--assets") && (v = value())) o.assets = v;
        else if (is("--screenshot") && (v = value())) o.screenshot = v;
        else if (is("--view") && (v = value())) o.view = v;
        else if (is("--seconds") && (v = value())) o.seconds = float(std::atof(v));
        else {
            std::fputs(USAGE, stdout);
            return is("--help") ? 0 : 1;
        }
    }
    rats::set_assets(o.assets);
    if (o.staged() && o.view != "menu") {
        const struct { const char* view; int level; } levels[] = {
            {"dacha", 4}, {"bureau", rats::BUREAU}, {"computer", rats::BUREAU}, {"contracts", rats::BUREAU}, {"paper", rats::BUREAU}, {"packing", rats::BUREAU},
            {"pool", rats::BUREAU}, {"shop", rats::BUREAU}, {"signed", rats::BUREAU}, {"wide", 13},
            {"tundra", 8}, {"steppe", 11}, {"giant", 10}, {"climb", 10}, {"crash", 10}};
        o.level = 2;
        for (const auto& l : levels) if (o.view == l.view) o.level = l.level;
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
