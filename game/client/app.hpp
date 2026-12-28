#pragma once
// The windowed game: menu, hosting or joining, input, camera, drawing and sound.
#include <memory>
#include <string>
#include <vector>

#include <spaghetti/audio.hpp>
#include <spaghetti/engine.hpp>
#include <spaghetti/portmap.hpp>

#include "session.hpp"

namespace rats::client {
    namespace engine = spaghetti::engine;
    namespace renderer = spaghetti::renderer;
    namespace input = spaghetti::input;
    namespace audio = spaghetti::audio;
    namespace anim = spaghetti::anim;

    enum Action {
        ActJump, ActSprint, ActGrab, ActThrow, ActUse, ActRotate, ActDown, ActRespawn, ActMenu, ActHelp,
        ActUp, ActLeft, ActRight, ActAccept, ActMenuDown, ActPaste, ActBeacon
    };
    enum Axis { AxMoveX, AxMoveY, AxLookX, AxLookY };

    // UI-01: what the player can turn down on its own. Everything scales the others.
    enum Volume { VolEverything, VolEngines, VolMachines, VolSignals, VolEffects, VolSurroundings, VolCount };

    // UI-02: which settings screen lies over the menu or the pause screen.
    enum class Screen { None, Settings, Sound, Language, Controls };

    struct Options {
        std::string assets = "assets";
        std::string name = "Comrade";
        std::string address = "127.0.0.1";
        uint16_t port = tune::NET_PORT;
        int level = BUREAU;            // where a hosted game starts: the bureau or a contract's site
        bool host = false, join = false;
        int volume[VolCount] = {10, 10, 10, 10, 10, 10};   // steps of ten percent
        int mouse = 5;                 // speed in steps of 20 %
        bool invert = false;           // mouse and stick: up is down
        bool fullscreen = false;
        std::string settings;          // file to keep name, address and volumes in; empty = the usual one
        bool upnp = true;              // ask the router to let friends in
        std::string screenshot;        // render a staged scene to this BMP and quit
        std::string view = "yard";     // menu | yard | site | crane | eyes | cab | seat | haul | truck | cargo | mold | river | hill | dacha | grave | invite | beacon | road
                                       // rats | bureau | computer | paper | tundra | steppe | giant | climb | crash | container | sound | rack | settings | language | controls
                                       // signed | inspection | obituary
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
    };

    struct RatAnim {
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

    struct App {
        Options options;
        Mode mode = Mode::Menu;

        // session
        std::unique_ptr<Sim> sim;          // hosting
        Host host;
        Client net;                        // joined
        net::PortMap portmap;              // hosting: the router's part (NET-11)
        uint32_t own_host = 0;             // our address on the local network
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
        float drum_angle = 0.0f, truck_drum = 0.0f, wheel_angle[tune::MOLDS] = {};
        audio::Audio audio;
        std::vector<int> sounds;
        int loop_mixer = -1, loop_steam = -1, loop_crane = -1, loop_roll = -1, loop_tracks = -1, loop_reverse = -1, loop_ambient = -1;
        int loop_motor[tune::VEHICLES] = {-1, -1, -1, -1};
        int sound_airbrake = -1;
        MotorSound motors[tune::VEHICLES];
        float wheel_spin[tune::VEHICLES] = {};
        uint32_t heard = 0;                // newest event already played

        // menu
        int menu_row = 0;
        float cursor = 0.0f, set_cursor = 0.0f;   // where the marks of the chosen rows are drawn: they glide there
        Screen screen = Screen::None;
        int set_row = 0, set_drag = -1;    // chosen row, and the bar being dragged
        std::string message;               // why the last session ended
        std::string notice;                // pause screen: what was copied
        float last_mouse_x = -1.0f, last_mouse_y = -1.0f;
        int frames = 0;
        float frame_dt = 0.0f;
    };

    // Name and last address, kept between runs.
    void load_settings(Options* o);
    void save_settings(const Options& o);
    // CON-05: the host's campaign, one line per finished contract.
    void load_ledger(Ledger* l);
    void save_ledger(const Ledger& l);

    bool app_load(App* app, engine::Engine* e);
    engine::GameHooks app_hooks(App* app);

    // scene.cpp
    float vehicle_yaw(const GameState& s, int vehicle);   // where its cab looks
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
    void settings_back(App* app);                   // to the screen before, saving everything
    void apply_fullscreen(App* app, engine::Engine* e);
    bool start_hosting(App* app, engine::Engine* e);
    void start_joining(App* app, engine::Engine* e, const std::string& address);
    void leave_session(App* app, engine::Engine* e, const char* why);
}
