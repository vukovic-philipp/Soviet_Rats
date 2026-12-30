// BUR: the container where contracts are signed. Rats walk around in it; one of them works the computer.
#include <algorithm>

#include "sim_internal.hpp"

namespace rats::detail {
    using namespace tune;

    namespace {
        // Moves the cursor: through the contracts of a category, or to the first one of the next category.
        void browse(Desk& d, const Ledger& book, int up_down, int left_right) {
            Category category = contract_at(d.contract).category;
            if (left_right) {
                const int n = int(Category::Count);
                category = Category((int(category) + left_right + n) % n);
                d.contract = offers_in(book, category).front();
                return;
            }
            const std::vector<int> list = offers_in(book, category);
            const int at = int(std::find(list.begin(), list.end(), d.contract) - list.begin()), n = int(list.size());
            d.contract = list[size_t((at + up_down + n) % n)];
        }

        int direction(float axis) { return axis > 0.5f ? 1 : axis < -0.5f ? -1 : 0; }
    }

    void desk_operate(Sim* sim, int player, const PlayerInput& in, const bool* pressed) {
        Desk& d = sim->state.desk;
        Ledger& book = sim->state.ledger;
        const Contract& plan = contract_at(d.contract);
        PlayerRuntime& rt = sim->players[player];
        const int x = direction(in.move_x), y = direction(in.move_y);
        const int step_x = x != rt.nav_x ? x : 0, step_y = y != rt.nav_y ? y : 0;      // once per push of the stick
        rt.nav_x = x;
        rt.nav_y = y;
        if (d.signing > 0.0f) return;

        const auto open = [&](DeskPage page, int row = 0) { d.page = page; d.row = uint8_t(row); };
        const auto scroll = [&](int rows) { if (rows > 0) d.row = uint8_t((int(d.row) - step_y + rows) % rows); };
        const bool ok = pressed[PressUse] || pressed[PressGrab], back = pressed[PressThrow];
        Sound sound = Sound::Click;
        bool heard = back || ok || step_x || step_y;

        switch (d.page) {
            case DeskPage::Home:                               // BUR-05
                if (back) d.user = NOBODY;
                else if (ok) open(d.row == HomeContracts ? DeskPage::Contracts : d.row == HomePool ? DeskPage::Pool : DeskPage::Shop);
                else scroll(HomeRows);
                break;
            case DeskPage::Contracts:
                if (back) open(DeskPage::Home, HomeContracts);
                else if (ok) { open(DeskPage::Paper); sound = Sound::Grab; }
                else if (step_x || step_y) browse(d, book, -step_y, step_x);
                break;
            case DeskPage::Paper:
                if (back) open(DeskPage::Contracts);
                else if (ok) { open(DeskPage::Packing); sim->state.loadout = usual_loadout(book, plan); }
                else heard = false;
                break;
            case DeskPage::Packing:                            // LOAD-01
                if (back) open(DeskPage::Paper);
                else if (ok && d.row == LoadMachines) open(DeskPage::Machines);
                else if (ok && d.row == LoadSign) {
                    d.signing = SIGN_SECONDS;                  // BUR-04
                    emit(sim, Sound::Tamp, BUREAU_SCREEN);
                    sound = Sound::Ding;
                } else if (ok) d.row = LoadSign;               // done counting
                else if (step_x && d.row != LoadMachines && d.row != LoadSign) {
                    if (!change_loadout(&sim->state.loadout, plan, d.row, step_x)) sound = Sound::Buzzer;
                } else if (step_y) scroll(LoadRows);
                else heard = false;
                break;
            case DeskPage::Machines: {                         // LOAD-05
                const std::vector<int> ours = pool_of(book);
                if (back) open(DeskPage::Packing, LoadMachines);
                else if (ok) {
                    if (d.row >= ours.size() || !toggle_machine(&sim->state.loadout, book, ours[d.row])) sound = Sound::Buzzer;
                } else if (step_x) {
                    if (d.row >= ours.size() || !change_machine(&sim->state.loadout, book, ours[d.row], step_x)) sound = Sound::Buzzer;
                } else if (step_y) scroll(int(ours.size()));
                else heard = false;
                break;
            }
            case DeskPage::Pool:                               // SHOP-03
                if (back) open(DeskPage::Home, HomePool);
                else if (step_y) scroll(int(pool_of(book).size()));
                else heard = false;
                break;
            case DeskPage::Shop: {                             // SHOP-04: never sold out
                const std::vector<int> offers = shop_list();
                if (back) open(DeskPage::Home, HomeShop);
                else if (ok) {
                    const int chosen = d.row < offers.size() ? offers[d.row] : -1;
                    if (chosen >= 0 && book.bulbles >= machines()[size_t(chosen)].price && owned_of(book, chosen) < MAX_OWNED) {
                        book.bulbles -= machines()[size_t(chosen)].price;
                        book.owned[size_t(chosen)]++;
                        sound = Sound::Fanfare;
                    } else sound = Sound::Buzzer;
                } else if (step_x || step_y) {             // up/down along a shelf, left/right to the next one
                    int shelf = shelf_of(offers[std::min<size_t>(d.row, offers.size() - 1)]);
                    if (step_x) shelf = (shelf + step_x + SHELVES) % SHELVES;
                    int first = 0, room = 0;
                    for (size_t i = 0; i < offers.size(); i++) if (shelf_of(offers[i]) == shelf && !room++) first = int(i);
                    d.row = uint8_t(step_x ? first : first + (int(d.row) - first - step_y + room) % room);
                }
                else heard = false;
                break;
            }
            case DeskPage::Count: break;
        }
        if (heard) emit(sim, sound, BUREAU_SCREEN);
    }

    void desk_sit(Sim* sim, int player) {
        Desk& d = sim->state.desk;
        if (d.user != NOBODY) return;
        d.user = uint8_t(player);
        d.page = DeskPage::Home;
        d.row = 0;
        sim_teleport_player(sim, player, BUREAU_STOOL + glm::vec3(0, 0.33f + RAT_FEET, 0), sim->state.players[player].yaw);
        sim->players[player].nav_x = sim->players[player].nav_y = 0;
        emit(sim, Sound::Click, BUREAU_SCREEN);
    }

    // Returns the level to load now, or NO_LEVEL.
    int bureau_tick(Sim* sim) {
        Desk& d = sim->state.desk;
        if (d.signing <= 0.0f) return NO_LEVEL;
        d.signing -= DT;
        return d.signing <= 0.0f ? d.contract : NO_LEVEL;
    }
}
