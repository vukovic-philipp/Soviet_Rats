#include "ui.hpp"

#include <algorithm>
#include <cmath>

#include "settings.hpp"

namespace rats::client {
    namespace renderer = spaghetti::renderer;

    namespace {
        const char* font_name(Face f) { return f == Face::Poster ? "poster" : "roboto"; }
        // Height of the middle of the capitals below the top of the text, at scale 1.
        float capitals(Face f) { return f == Face::Poster ? 15.3f : 15.6f; }
        constexpr float TAU = 6.2831853f;

        struct Piece { std::string text; bool key; };

        // "[E] sign" -> key E, " sign"
        std::vector<Piece> pieces(const std::string& written) {
            const std::string line = with_keys(written);
            std::vector<Piece> out;
            for (size_t at = 0; at < line.size();) {
                const size_t open = line.find('[', at), close = open == std::string::npos ? open : line.find(']', open);
                if (close == std::string::npos) { out.push_back({line.substr(at), false}); break; }
                if (open > at) out.push_back({line.substr(at, open - at), false});
                out.push_back({line.substr(open + 1, close - open - 1), true});
                at = close + 1;
            }
            return out;
        }

        std::vector<std::string> split(const std::string& s) {
            std::vector<std::string> out;
            for (size_t at = 0;;) {
                const size_t end = s.find('\n', at);
                out.push_back(s.substr(at, end == std::string::npos ? end : end - at));
                if (end == std::string::npos) return out;
                at = end + 1;
            }
        }

        constexpr float KEY_TEXT = 0.82f, KEY_PAD = 7.0f;   // letters on a key relative to the text; space beside them
    }

    Ui::Ui(spaghetti::engine::Engine* e) : r(&e->renderer) {
        renderer::renderer_ui_size(r, &w, &h);
        k = std::max(0.6f, h / 720.0f);
    }

    // --- shapes ---

    void Ui::rect(float x, float y, float rw, float rh, glm::vec4 c) { renderer::renderer_ui_rect(r, x, y, rw, rh, c); }
    void Ui::box(float x, float y, float rw, float rh, float radius, glm::vec4 c, float softness) {
        renderer::renderer_ui_box(r, x, y, rw, rh, radius, c, softness);
    }
    void Ui::poly(const std::vector<glm::vec2>& points, glm::vec4 c) { renderer::renderer_ui_polygon(r, points.data(), int(points.size()), c); }

    void Ui::line(glm::vec2 a, glm::vec2 b, float thick, glm::vec4 c) {
        const glm::vec2 d = b - a, side = glm::vec2(-d.y, d.x) * (thick / 2 / std::max(glm::length(d), 1e-3f));
        poly({a + side, b + side, b - side, a - side}, c);
    }

    void Ui::slant(float x, float y, float rw, float rh, float lean, glm::vec4 c) {
        poly({{x + lean, y}, {x + rw + lean, y}, {x + rw, y + rh}, {x, y + rh}}, c);
    }

    void Ui::star(float x, float y, float radius, glm::vec4 c) {
        std::vector<glm::vec2> p;
        for (int i = 0; i < 10; i++) {
            const float a = TAU * float(i) / 10, d = i % 2 ? radius * 0.42f : radius;
            p.push_back({x + std::sin(a) * d, y - std::cos(a) * d});
        }
        poly(p, c);
    }

    void Ui::onion(float x, float y, float radius, glm::vec4 c, glm::vec4 ink) {
        // the right half from the sprout down to the root, in radii
        const glm::vec2 half[] = {{0.05f, -1.25f}, {0.14f, -0.86f}, {0.4f, -0.62f}, {0.74f, -0.38f}, {0.94f, -0.04f}, {0.96f, 0.28f}, {0.8f, 0.6f}, {0.5f, 0.82f}, {0.14f, 0.9f}};
        const auto shape = [&](float squeeze, float grow) {
            std::vector<glm::vec2> p;
            const auto put = [&](glm::vec2 q, float side) {
                const glm::vec2 out = grow * glm::normalize(q);
                p.push_back({x + side * (q.x * squeeze * radius + out.x), y + q.y * radius + out.y});
            };
            for (const glm::vec2& q : half) put(q, 1.0f);
            for (int i = int(std::size(half)) - 1; i >= 0; i--) put(half[i], -1.0f);
            return p;
        };
        const float edge = std::max(1.0f, radius * 0.11f);
        if (ink.a > 0.0f) poly(shape(1.0f, edge), ink);
        poly(shape(1.0f, 0.0f), c);
        if (ink.a <= 0.0f || radius < 7.0f) return;
        for (float squeeze : {0.62f, 0.2f})                       // the skins: thin lines from sprout to root
            for (float side : {-1.0f, 1.0f})
                for (size_t i = 1; i + 1 < std::size(half); i++)
                    line({x + side * half[i].x * squeeze * radius, y + half[i].y * radius},
                         {x + side * half[i + 1].x * squeeze * radius, y + half[i + 1].y * radius}, edge * 0.6f, ink);
    }

    void Ui::tick(float x, float y, float size, glm::vec4 c) {
        line({x - size * 0.5f, y}, {x - size * 0.12f, y + size * 0.38f}, size * 0.24f, c);
        line({x - size * 0.2f, y + size * 0.4f}, {x + size * 0.5f, y - size * 0.42f}, size * 0.24f, c);
    }

    void Ui::burst(glm::vec2 centre, int rays, float turn, glm::vec4 c, const std::vector<glm::vec2>& inside) {
        const float far = 2 * (w + h);
        for (int i = 0; i < rays; i++) {
            const float a = turn + TAU * float(i) / float(rays), b = a + TAU / float(rays) / 2;
            std::vector<glm::vec2> p{centre, centre + far * glm::vec2(std::cos(a), std::sin(a)), centre + far * glm::vec2(std::cos(b), std::sin(b))};
            for (size_t e = 0; e < inside.size() && !p.empty(); e++) {        // Sutherland-Hodgman; `inside` runs clockwise
                const glm::vec2 from = inside[e], along = inside[(e + 1) % inside.size()] - from;
                const auto depth = [&](glm::vec2 q) { return along.x * (q.y - from.y) - along.y * (q.x - from.x); };
                std::vector<glm::vec2> kept;
                for (size_t n = 0; n < p.size(); n++) {
                    const glm::vec2 s = p[n], t = p[(n + 1) % p.size()];
                    const float ds = depth(s), dt = depth(t);
                    if (ds >= 0.0f) kept.push_back(s);
                    if ((ds >= 0.0f) != (dt >= 0.0f)) kept.push_back(s + (t - s) * (ds / (ds - dt)));
                }
                p = kept;
            }
            if (p.size() >= 3) poly(p, c);
        }
    }

    // --- text ---

    float Ui::width(float scale, const std::string& s, Face f) const { return renderer::renderer_ui_text_width(r, scale * k, s.c_str(), font_name(f)); }
    float Ui::fit(float scale, float room, const std::string& s, Face f) const {
        const float tw = width(scale, s, f);
        return tw > room ? scale * room / tw : scale;
    }
    void Ui::text(float x, float y, float scale, glm::vec4 c, const std::string& s, Face f) {
        renderer::renderer_ui_text(r, x, y, scale * k, c, s.c_str(), font_name(f));
    }
    void Ui::centred(float x, float y, float scale, glm::vec4 c, const std::string& s, Face f) { text(x - width(scale, s, f) / 2, y, scale, c, s, f); }
    void Ui::text_in(float x, float y, float room, float scale, glm::vec4 c, const std::string& s, Face f) {
        const float small = fit(scale, room, s, f);
        text(x, y + (scale - small) * 16 * k, small, c, s, f);
    }
    void Ui::centred_in(float x, float y, float room, float scale, glm::vec4 c, const std::string& s, Face f) {
        const float small = fit(scale, room, s, f);
        centred(x, y + (scale - small) * 16 * k, small, c, s, f);
    }
    void Ui::at(float x, float y, float room, float scale, glm::vec4 c, const std::string& s, Face f, Side side) {
        scale = fit(scale, room, s, f);
        const float shift = side == Side::Left ? 0.0f : side == Side::Middle ? 0.5f : 1.0f;
        text(x - shift * width(scale, s, f), y - capitals(f) * scale * k, scale, c, s, f);
    }
    void Ui::outlined(float x, float y, float scale, glm::vec4 c, glm::vec4 ink, float thick, const std::string& s, Face f) {
        for (int i = 0; i < 16; i++) text(x + thick * std::cos(TAU * float(i) / 16), y + thick * std::sin(TAU * float(i) / 16), scale, ink, s, f);
        text(x, y, scale, c, s, f);
    }

    std::string Ui::wrap(const std::string& text, float scale, float room) const {
        std::string out, line;
        for (size_t start = 0; start < text.size();) {
            const size_t end = std::min(text.find(' ', start), text.size());
            const std::string word = text.substr(start, end - start);
            if (!line.empty() && width(scale, line + " " + word) > room) {
                out += line + "\n";
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
            start = end + 1;
        }
        return out + line;
    }

    float Ui::paragraph(float x, float y, float room, int lines, float scale, glm::vec4 c, const std::string& s) {
        std::string out = wrap(s, scale, room);
        const auto count = [&] { return 1 + int(std::count(out.begin(), out.end(), '\n')); };
        while (count() > lines && scale > 0.2f) {
            scale *= 0.94f;
            out = wrap(s, scale, room);
        }
        text(x, y, scale, c, out);
        return float(count()) * 32 * scale * k;
    }

    float Ui::rich_width(float scale, const std::string& s) const {
        float widest = 0.0f;
        for (const std::string& row : split(s)) {
            float sum = 0.0f;
            for (const Piece& p : pieces(row))
                sum += p.key ? std::max(width(scale * KEY_TEXT, p.text, Face::Poster) + 2 * KEY_PAD * scale * 2 * k, 30 * scale * k) : width(scale, p.text);
            widest = std::max(widest, sum);
        }
        return widest;
    }

    void Ui::rich(float x, float y, float scale, glm::vec4 c, const std::string& s, Side side) {
        const float u = scale * k, shift = side == Side::Left ? 0.0f : side == Side::Middle ? 0.5f : 1.0f;
        for (const std::string& row : split(s)) {
            const float middle = y + RICH_LINE * u / 2;
            float cx = x - shift * rich_width(scale, row);
            for (const Piece& p : pieces(row)) {
                if (!p.key) {
                    at(cx, middle, 1e9f, scale, c, p.text);
                    cx += width(scale, p.text);
                    continue;
                }
                const float kw = std::max(width(scale * KEY_TEXT, p.text, Face::Poster) + 2 * KEY_PAD * 2 * u, 30 * u), top = middle - 17 * u;
                const float edge = std::max(1.0f, 2.2f * u);
                box(cx - edge, top - edge, kw + 2 * edge, 36 * u + 2 * edge, 8 * u, INK);
                box(cx, top, kw, 36 * u, 6 * u, {0.72f, 0.64f, 0.5f, 1});       // the side of the key
                box(cx, top, kw, 30 * u, 6 * u, CREAM);
                at(cx + kw / 2, top + 15 * u, 1e9f, scale * KEY_TEXT, INK, p.text, Face::Poster, Side::Middle);
                cx += kw;
            }
            y += RICH_LINE * u;
        }
    }

    void Ui::rich_at(float x, float y, float room, float scale, glm::vec4 c, const std::string& s, Side side) {
        const float rw = rich_width(scale, s);
        if (rw > room) scale *= room / rw;
        rich(x, y - RICH_LINE / 2 * scale * k, scale, c, s, side);
    }

    // --- furniture ---

    void Ui::card(float x, float y, float rw, float rh, glm::vec4 fill) {
        const float edge = 2.5f * k, round = 7 * k;
        box(x + 2 * k, y + 7 * k, rw, rh, round, {0, 0, 0, 0.42f}, 11 * k);
        box(x - edge, y - edge, rw + 2 * edge, rh + 2 * edge, round + edge, INK);
        box(x, y, rw, rh, round, fill);
    }

    void Ui::ribbon(float x, float y, float rw, float rh, glm::vec4 c, glm::vec4 ink, float scale, const std::string& s) {
        const float lean = rh * 0.28f, left = x - (rw + lean) / 2, edge = 2.5f * k;
        slant(left + 4 * k, y + 5 * k, rw, rh, lean, {0, 0, 0, 0.35f});
        slant(left - edge * 1.3f, y - edge, rw + 2.6f * edge, rh + 2 * edge, lean, INK);
        slant(left, y, rw, rh, lean, c);
        at(x, y + rh / 2, rw - 40 * k, scale, ink, s, Face::Poster, Side::Middle);
    }

    void Ui::bar(float x, float y, float rw, float rh, float part, glm::vec4 c, float mark) {
        const float edge = std::max(1.0f, 1.8f * k);
        box(x - edge, y - edge, rw + 2 * edge, rh + 2 * edge, rh / 2 + edge, INK);
        box(x, y, rw, rh, rh / 2, {0.42f, 0.37f, 0.33f, 1});
        part = std::clamp(part, 0.0f, 1.0f);
        if (part > 0.0f) {
            const float filled = std::max(rh, rw * part);
            box(x, y, filled, rh, rh / 2, c);
            box(x + rh * 0.35f, y + rh * 0.18f, filled - rh * 0.7f, rh * 0.26f, rh * 0.13f, {1, 1, 1, 0.35f});
        }
        if (mark >= 0.0f) rect(x + rw * mark - k, y - 3 * k, 2 * k, rh + 6 * k, INK);
    }

    void Ui::label(float x, float y, float scale, glm::vec4 c, const std::string& s) {
        const float all = rich_width(scale, s), room = w - 60 * k;
        if (all > room) scale *= room / all;
        const float tw = rich_width(scale, s), th = float(1 + std::count(s.begin(), s.end(), '\n')) * RICH_LINE * scale * k;
        box(x - tw / 2 - 14 * k, y - 5 * k, tw + 28 * k, th + 10 * k, 9 * k, GLASS);
        rich(x, y, scale, c, s, Side::Middle);
    }

    void Ui::world_label(glm::vec3 where, float scale, glm::vec4 c, const std::string& s, float part, glm::vec4 dot) {
        float x, y;
        if (!renderer::renderer_project(r, where, &x, &y) || x < -100 || x > w + 100 || y < -100 || y > h + 100) return;
        const std::vector<std::string> rows = split(s);
        const float u = scale * k, pad = 9 * k, dot_room = dot.a > 0.0f ? 24 * u : 0.0f;
        float tw = width(scale, rows[0], Face::Poster) + dot_room;
        for (size_t i = 1; i < rows.size(); i++) tw = std::max(tw, width(scale, rows[i]));
        const float bw = tw + 2 * pad, bh = float(rows.size()) * 34 * u + 8 * k + (part >= 0.0f ? 11 * k : 0.0f);
        if (x - bw / 2 < busy.x && y < busy.y) return;
        box(x - bw / 2, y, bw, bh, 6 * k, GLASS);
        poly({{x - 6 * k, y + bh}, {x + 6 * k, y + bh}, {x, y + bh + 7 * k}}, GLASS);
        float line_y = y + 4 * k + 17 * u;
        if (dot.a > 0.0f) circle(x - tw / 2 + 8 * u, line_y, 8 * u, dot);
        at(x + dot_room / 2, line_y, 1e9f, scale, c, rows[0], Face::Poster, Side::Middle);
        for (size_t i = 1; i < rows.size(); i++) {
            line_y += 34 * u;
            at(x, line_y, 1e9f, scale, CREAM, rows[i], Face::Body, Side::Middle);
        }
        if (part >= 0.0f) bar(x - tw / 2, y + bh - 12 * k, tw, 5 * k, part, part >= 1.0f ? GREEN : MUSTARD);
    }
}
