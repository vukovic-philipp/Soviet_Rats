// SAV-03: the userData folder. settings.cfg, and one file per playthrough in Playtroughs.
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <sstream>

#include "app.hpp"
#include "lang.hpp"

namespace rats::client {
    namespace {
        std::string private_folder() {
            char* dir = SDL_GetPrefPath("SovietRats", "SovietRats");
            const std::string path = dir ? dir : "";
            SDL_free(dir);
            return path;
        }

        bool read_text(const std::string& path, std::string* out) {
            size_t size = 0;
            void* data = SDL_LoadFile(path.c_str(), &size);
            if (!data) return false;
            out->assign(static_cast<const char*>(data), size);
            SDL_free(data);
            return true;
        }

        // Written beside the old file, then swapped, so a crash or a full disk never costs the old one.
        bool write_text(const std::string& path, const std::string& text) {
            const std::string fresh = path + ".new";
            if (SDL_SaveFile(fresh.c_str(), text.data(), text.size()) && SDL_RenamePath(fresh.c_str(), path.c_str())) return true;
            SDL_Log("could not write %s: %s", path.c_str(), SDL_GetError());
            return false;
        }

        std::string settings_file(const Options& o) { return o.settings.empty() ? user_folder(o) + "settings.cfg" : o.settings; }

        // settings.txt of older versions: name, address, six volumes, then "key value".
        void parse_old_settings(const std::string& text, Settings* s) {
            std::istringstream in(text);
            std::string line, rewritten;
            if (std::getline(in, line)) rewritten += "name = " + line + "\n";
            if (std::getline(in, line)) rewritten += "address = " + line + "\n";
            const char* const names[VolCount] = {"everything", "engines", "machines", "signals", "effects", "surroundings"};
            int step = 0;
            for (int i = 0; i < VolCount && in >> step; i++) rewritten += std::string("volume.") + names[i] + " = " + std::to_string(step) + "\n";
            in.clear();
            for (std::string key, value; in >> key >> value;) rewritten += key + " = " + value + "\n";
            settings_parse(rewritten, s);
        }

        // campaign.txt of older versions: bulbles, then a line per finished contract.
        void import_campaign(const Options& o) {
            std::string text;
            if (!o.user_data.empty() || !read_text(private_folder() + "campaign.txt", &text)) return;
            Sim sim;
            if (!sim_create(&sim, BUREAU)) return;
            std::istringstream in(text);
            Ledger& book = sim.state.ledger;
            in >> book.bulbles;
            book.bulbles = std::max(book.bulbles, 0);
            for (int id = 0, stars = 0; in >> id >> stars;)
                if (id >= 0 && id < int(contracts().size()) && stars >= 0 && stars <= 3) book.stars[id] = uint8_t(stars + 1);
            const std::string name = suggest_name({});
            write_text(new_save_path(o, name), save_write(sim, {name, int64_t(std::time(nullptr)), 0.0}));
            sim_destroy(&sim);
        }
    }

    bool keeps_files(const Options& o) { return !o.hidden() || !o.user_data.empty(); }

    std::string user_folder(const Options& o) {
        std::string path = o.user_data;
        if (path.empty()) {
            // beside the game if somebody put the folder there (a copy on a stick), otherwise where the system keeps such things
            const char* base = SDL_GetBasePath();
            const std::string beside = std::string(base ? base : "") + "userData";
            path = SDL_GetPathInfo(beside.c_str(), nullptr) ? beside : private_folder() + "userData";
        }
        if (path.back() != '/' && path.back() != '\\') path += '/';
        return path;
    }

    void load_settings(Options* o) {
        std::string text;
        if (read_text(settings_file(*o), &text)) {
            if (text.find('=') == std::string::npos) parse_old_settings(text, o);
            else settings_parse(text, o);
        } else if (o->settings.empty() && o->user_data.empty() && read_text(private_folder() + "settings.txt", &text)) {
            parse_old_settings(text, o);
        }
    }

    void save_settings(App* app) {
        const Options& o = app->options;
        if (!keeps_files(o) && o.settings.empty()) return;       // automated runs leave the player's file alone
        const std::string text = settings_text(o);
        if (text == app->saved_settings) return;
        if (o.settings.empty()) SDL_CreateDirectory(user_folder(o).c_str());
        if (write_text(settings_file(o), text)) app->saved_settings = text;
    }

    std::string saves_folder(const Options& o) { return user_folder(o) + "Playtroughs/"; }

    std::vector<SaveFile> list_saves(const Options& o) {
        std::vector<SaveFile> out;
        if (!keeps_files(o)) return out;
        const std::string folder = saves_folder(o);
        if (!SDL_GetPathInfo(folder.c_str(), nullptr)) {
            SDL_CreateDirectory(folder.c_str());
            import_campaign(o);
        }
        int count = 0;
        char** files = SDL_GlobDirectory(folder.c_str(), "*.sav", 0, &count);
        for (int i = 0; files && i < count; i++) {
            SaveFile f;
            f.path = folder + files[i];
            std::string text;
            f.good = read_text(f.path, &text) && save_peek(text, &f.top);
            if (!f.good || f.top.info.name.empty()) f.top.info.name = std::string(files[i]).substr(0, std::string(files[i]).size() - 4);
            out.push_back(f);
        }
        SDL_free(files);
        std::stable_sort(out.begin(), out.end(), [](const SaveFile& a, const SaveFile& b) {
            return a.good != b.good ? a.good : a.top.info.saved > b.top.info.saved;
        });
        return out;
    }

    std::string new_save_path(const Options& o, const std::string& name) {
        std::string file;
        for (char c : name) file += std::isalnum((unsigned char)c) || c == '-' || c == ' ' ? c : '_';
        while (!file.empty() && file.back() == ' ') file.pop_back();
        while (!file.empty() && file.front() == ' ') file.erase(0, 1);
        // not empty, and not one of the names Windows keeps for devices
        if (file.size() < 5) file = "yard " + file;
        SDL_CreateDirectory(saves_folder(o).c_str());
        std::string path = saves_folder(o) + file + ".sav";
        for (int n = 2; SDL_GetPathInfo(path.c_str(), nullptr); n++) path = saves_folder(o) + file + " " + std::to_string(n) + ".sav";
        return path;
    }

    std::string suggest_name(const std::vector<SaveFile>& saves) {
        for (int n = 1;; n++) {
            char name[64];
            std::snprintf(name, sizeof(name), tr("Brigade %d"), n);
            if (std::none_of(saves.begin(), saves.end(), [&](const SaveFile& f) { return f.top.info.name == name; })) return name;
        }
    }

    bool load_playthrough(App* app, const std::string& path) {
        std::string text;
        return read_text(path, &text) && save_read(app->sim.get(), text, &app->playthrough);
    }

    bool save_playthrough(App* app) {
        if (!app->sim || !app->sim->world.impl || app->save_path.empty()) return true;
        app->playthrough.saved = int64_t(std::time(nullptr));
        app->since_save = 0.0f;
        app->saved_level = level_of(app->sim->state);
        return write_text(app->save_path, save_write(*app->sim, app->playthrough));
    }

    bool delete_save(const std::string& path) { return SDL_RemovePath(path.c_str()); }
}
