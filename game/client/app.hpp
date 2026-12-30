#pragma once
// The windowed game: menu, hosting or joining, input, camera, drawing and sound.
#include <memory>
#include <string>
#include <vector>

#include <spaghetti/audio.hpp>
#include <spaghetti/engine.hpp>
#include <spaghetti/portmap.hpp>

#include "save.hpp"
#include "session.hpp"
#include "settings.hpp"

namespace rats::client {
    namespace engine = spaghetti::engine;
    namespace renderer = spaghetti::renderer;
    namespace audio = spaghetti::audio;
    namespace anim = spaghetti::anim;

    // UI-02: which settings screen lies over the menu or the pause screen.
    enum class Screen { None, Settings, Game, Picture, Sound, Controls, Language, Keys };
    // UI-06: the pages of the menu.
    enum class Page { Main, Play, New, Load, Slot, Join };

    // What the player set, and what the command line says about this run.
    struct Options : Settings {
        std::string assets = "assets";
        uint16_t port = tune::NET_PORT;
        int level = BUREAU;            // where a hosted game starts: the bureau or a contract's site
        bool host = false, join = false;
        std::string load;              // name of the playthrough to go on with
        std::string settings;          // file to keep the settings in; empty = settings.cfg in the userData folder
        std::string user_data;         // that folder; empty = the usual one
        bool upnp = true;              // ask the router to let friends in
        std::string screenshot;        // render a staged scene to this BMP and quit
        std::string view = "yard";     // menu | yard | site | crane | eyes | cab | seat | haul | truck | cargo | mold | river | hill | dacha | grave | invite | beacon | road
                                       // rats | bureau | computer | paper | stairs | tundra | steppe | large | gigantic | climb | crash | container | sound | rack | settings | game | picture | keys | language | controls
                                       // signed | inspection | obituary | play | new | load | slot | join | contracts | packing | machines | pool | shop | wide
                                       // map | lot | away | on_the_road | around (a generated world, see land and seed)
        Land land = Land::Count;       // --land, --seed: a site in a generated world, for a look around
        uint32_t seed = 0;
        float seconds = 0.0f;          // > 0: hidden window, quit after this long (automated runs)
        bool hidden() const { return seconds > 0.0f || !screenshot.empty(); }
        bool staged() const { return !screenshot.empty() && seconds <= 0.0f; }
    };

    enum class Mode { Menu, Hosting, Joined };

    // Every rat wears its own colour, and so does its name.
    inline const glm::vec4 HAT_COLOURS[tune::MAX_PLAYERS] = {
        {0.86f, 0.22f, 0.18f, 1}, {0.96f, 0.76f, 0.12f, 1}, {0.2f, 0.45f, 0.85f, 1}, {0.3f, 0.68f, 0.3f, 1}};

    // Renderables are re-issued every frame from a pool, so drawing is "immediate mode".
    struct Scene {
        std::vector<std::unique_ptr<renderer::Renderable>> pool;
        size_t used = 0;
        const World* world = nullptr;      // whose ground is loaded
    };

    struct RatAnim {
        float look = 0.0f;                 // at the wheel: how far the head is turned to the side
        anim::Animator body, arms;
        float busy = 0.0f;                 // how much the arms follow their own clip
        std::vector<float> arm_mask;
        anim::Matrices skin;               // read by the renderer at the end of the frame
    };

    // What a vehicle sounds like right now (VEH-10).
    struct MotorSound {
        bool running = false;
        double started = 0.0;              // when somebody got in
        float revs = 1.0f, volume = 0.0f;  // 1 = idling
        float speed = 0.0f;
        float tool = 0.0f;                 // sum of the joint positions, to notice movement
        float pump = 0.0f;                 // 0..1: hydraulics at work
        bool rolled = false;               // was fast enough for the brakes to hiss when it stops
    };

    // One playthrough in the userData folder.
    struct SaveFile {
        std::string path;
        SaveSummary top;
        bool good = false;                 // false: damaged, or from a newer version
    };

    // A cloud of steam (PRD-15) or exhaust smoke (VEH-12) on its way up. Only for the eye: every client has its own.
    struct Puff {
        glm::vec3 pos{0.0f}, vel{0.0f};
        float age = 0.0f, life = 1.0f, size = 0.3f, growth = 0.4f, density = 0.3f, turn = 0.0f;
        glm::vec3 colour{1.12f, 1.14f, 1.16f};
    };

    struct App {
        Options options;
        Mode mode = Mode::Menu;

        // session
        std::unique_ptr<Sim> sim;          // hosting
        Host host;
        Client net;                        // joined
        net::PortMap portmap;              // hosting: the router's part (NET-11)
        uint32_t own_host = 0;             // our address on the local network
        Playthrough playthrough;           // hosting: name and time played
        std::string save_path;             // its file; empty: this yard is not kept
        int saved_level = -100;            // where everybody was when it was last saved
        float since_save = 0.0f;
        std::string saved_settings;        // what is in settings.cfg
        Finder finder;                     // menu: yards on the same network
        Predictor predictor;
        int local = 0;                     // our player index

        // two states to blend between, and how far we are
        GameState previous, current;
        float since_snapshot = 0.0f;
        uint32_t ticks = 0, input_seq = 0;
        double clock = 0.0;

        // local controls
        PlayerInput input;
        float yaw = 0.0f, pitch = 0.0f;
        int level = -100;                  // the one the camera was set up for
        int seat = -1;                     // vehicle we sat in last frame
        float seat_yaw = 0.0f;
        float orbit = 8.0f;                // distance of the camera behind a vehicle
        bool paused = false, show_help = true;
        glm::vec3 camera{0.0f, 6.0f, 16.0f};

        // presentation
        Scene scene;
        RatAnim anim[tune::MAX_PLAYERS];
        float mixer_drum = 0.0f, mixer_lean = 0.955f, truck_drum[tune::VEHICLES] = {}, steam_open[tune::MOLDS] = {};   // 0 shut, 1 full pressure
        float steam_due[tune::MOLDS] = {}, wisp_due[tune::MOLDS] = {}, jet_due[tune::MOLDS] = {}, smoke_due[tune::VEHICLES] = {};
        std::vector<Puff> puffs;
        uint32_t puff_dice = 1;
        int puff_level = -100;             // where the puffs are
        struct { bool lit = false; glm::vec3 tip{0.0f}, mouth{0.0f}, ahead{0.0f}; float due = 0.0f, breath = 0.0f; } cigarettes[tune::MAX_PLAYERS];
        double tap_opened = -100.0;        // on our clock: when somebody last filled a bucket
        audio::Audio audio;
        std::vector<int> sounds;
        int loop_mixer = -1, loop_steam = -1, loop_crane = -1, loop_drill = -1, loop_roll = -1, loop_tracks = -1, loop_reverse = -1, loop_ambient = -1;
        int loop_motor[tune::VEHICLE_KINDS] = {-1, -1, -1, -1, -1};
        int sound_airbrake = -1;
        MotorSound motors[tune::VEHICLES];
        float wheel_spin[tune::VEHICLES] = {};
        float outriggers[tune::VEHICLES] = {-1, -1, -1, -1, -1, -1};  // of cranes: 0 in, 1 out and down, below 0 not drawn yet
        uint32_t heard = 0;                // newest event already played

        // menu
        Page page = Page::Main;
        int menu_row = 0;
        std::vector<SaveFile> saves;       // newest first
        int slot = 0;                      // the one looked at
        bool sure = false;                 // the next press deletes or resets
        std::string new_name;
        int capturing = -1;                // key screen: waiting for the new key of this row
        float cursor = 0.0f, set_cursor = 0.0f;   // where the marks of the chosen rows are drawn: they glide there
        Screen screen = Screen::None;
        int set_step = 1;                  // direction in which a choice is changed
        int set_row = 0, set_drag = -1;    // chosen row, and the bar being dragged
        std::string message;               // why the last session ended
        std::string notice;                // pause screen: what was copied
        float last_mouse_x = -1.0f, last_mouse_y = -1.0f;
        int frames = 0;
        float frame_dt = 0.0f;
    };

    // userdata.cpp
    bool keeps_files(const Options& o);                          // automated runs only touch a folder they were given
    std::string user_folder(const Options& o);
    void load_settings(Options* o);
    void save_settings(App* app);                                // only writes if something changed
    std::vector<SaveFile> list_saves(const Options& o);
    std::string new_save_path(const Options& o, const std::string& name);
    std::string suggest_name(const std::vector<SaveFile>& saves);
    bool load_playthrough(App* app, const std::string& path);    // into app->sim
    bool save_playthrough(App* app);
    bool delete_save(const std::string& path);

    bool app_load(App* app, engine::Engine* e);
    engine::GameHooks app_hooks(App* app);

    // scene.cpp
    float vehicle_yaw(const GameState& s, int vehicle);   // where its cab looks
    int machine_shown(const GameState& s, int player);    // SHOP-05: index in machines() of the one on this player's screen, or -1
    void draw_miniature(engine::Engine* e, float x, float y, float w, float h, int machine);   // its picture; draw_world adds the model
    void draw_world(App* app, engine::Engine* e, const GameState& view, float dt);
    // hud.cpp
    void draw_hud(App* app, engine::Engine* e, const GameState& view);
    void draw_waiting(engine::Engine* e, const char* text);      // while there is no world to show
    void menu_update(App* app, engine::Engine* e);
    void pause_update(App* app, engine::Engine* e);
    void settings_update(App* app, engine::Engine* e);
    void open_settings(App* app, input::Input* in, Screen screen);
    // app.cpp
    float volume_of(const App* app, Volume v);      // 0..1, as the ear hears it
    void preview_volume(App* app, Volume v);        // plays an example
    constexpr int KEYS_ROW = 2;                     // of the controls screen: leads to the keys
    void settings_back(App* app, engine::Engine* e);   // to the screen before, saving everything
    void apply_settings(App* app, engine::Engine* e);            // picture and keys
    void open_page(App* app, Page page, int row = 0);
    bool start_hosting(App* app, engine::Engine* e);             // options.level, not kept in a file
    bool start_playthrough(App* app, engine::Engine* e, const std::string& path, const std::string& new_name);   // an existing file, or a new one
    void start_joining(App* app, engine::Engine* e, const std::string& address);
    void leave_session(App* app, engine::Engine* e, const char* why);
}
