#pragma once
// The look of the interface: paper, ink outlines and red ribbons, like the models and the posters in the bureau.
// Building blocks only; what they say is in hud.cpp. Sizes are window pixels: multiply design sizes (720 high) by Ui::k.
#include <initializer_list>
#include <string>
#include <vector>

#include <spaghetti/engine.hpp>

namespace rats::client {
    inline const glm::vec4 WHITE{1, 1, 1, 1}, INK{0.12f, 0.09f, 0.09f, 1}, CREAM{0.98f, 0.94f, 0.84f, 1}, PAPER{0.95f, 0.91f, 0.8f, 1};
    inline const glm::vec4 RED{0.78f, 0.17f, 0.13f, 1}, DARK_RED{0.56f, 0.1f, 0.09f, 1}, MUSTARD{0.96f, 0.72f, 0.18f, 1};
    inline const glm::vec4 GREEN{0.3f, 0.66f, 0.3f, 1}, LIME{0.6f, 0.92f, 0.5f, 1}, FADED{0.45f, 0.37f, 0.3f, 1};
    inline const glm::vec4 SHADE{0.07f, 0.05f, 0.06f, 0.62f}, GLASS{0.1f, 0.07f, 0.08f, 0.8f};

    inline glm::vec4 faded(glm::vec4 c, float alpha) { return {glm::vec3(c), c.a * alpha}; }

    enum class Face { Body, Poster };   // Roboto for reading, Russo One for headlines, names, numbers and keys
    enum class Side { Left, Middle, Right };

    struct Ui {
        spaghetti::renderer::Renderer* r;
        float w = 1280, h = 720, k = 1;   // k scales the interface with the window height

        explicit Ui(spaghetti::engine::Engine* e);

        // shapes
        void rect(float x, float y, float rw, float rh, glm::vec4 c);
        void box(float x, float y, float rw, float rh, float radius, glm::vec4 c, float softness = 0.0f);
        void poly(const std::vector<glm::vec2>& points, glm::vec4 c);
        void line(glm::vec2 a, glm::vec2 b, float thick, glm::vec4 c);
        void slant(float x, float y, float rw, float rh, float lean, glm::vec4 c);          // the top edge is shifted right by lean
        void circle(float x, float y, float radius, glm::vec4 c) { box(x - radius, y - radius, 2 * radius, 2 * radius, radius, c); }
        void star(float x, float y, float radius, glm::vec4 c);
        void onion(float x, float y, float radius, glm::vec4 c, glm::vec4 ink);              // our emblem
        void tick(float x, float y, float size, glm::vec4 c);
        void burst(glm::vec2 centre, int rays, float turn, glm::vec4 c, const std::vector<glm::vec2>& inside);   // cut to a convex shape

        // text; the *_in ones shrink it to fit: other languages are longer
        float width(float scale, const std::string& s, Face f = Face::Body) const;
        float fit(float scale, float room, const std::string& s, Face f = Face::Body) const;
        void text(float x, float y, float scale, glm::vec4 c, const std::string& s, Face f = Face::Body);
        void centred(float x, float y, float scale, glm::vec4 c, const std::string& s, Face f = Face::Body);
        void text_in(float x, float y, float room, float scale, glm::vec4 c, const std::string& s, Face f = Face::Body);
        void centred_in(float x, float y, float room, float scale, glm::vec4 c, const std::string& s, Face f = Face::Body);
        // One line whose capitals are centred on height y; x is its left end, middle or right end.
        void at(float x, float y, float room, float scale, glm::vec4 c, const std::string& s, Face f = Face::Body, Side side = Side::Left);
        void outlined(float x, float y, float scale, glm::vec4 c, glm::vec4 ink, float thick, const std::string& s, Face f = Face::Poster);
        std::string wrap(const std::string& text, float scale, float room) const;
        // A paragraph of at most `lines` lines; smaller letters if it needs more. Returns its height.
        float paragraph(float x, float y, float room, int lines, float scale, glm::vec4 c, const std::string& s);

        // Text in which [E] is drawn as a key. Lines are RICH_LINE * scale * k apart.
        static constexpr float RICH_LINE = 42.0f;
        float rich_width(float scale, const std::string& s) const;
        void rich(float x, float y, float scale, glm::vec4 c, const std::string& s, Side side = Side::Left);
        void rich_at(float x, float y, float room, float scale, glm::vec4 c, const std::string& s, Side side = Side::Left);   // one line, like at()

        // furniture
        void card(float x, float y, float rw, float rh, glm::vec4 fill = PAPER);                     // paper with outline and shadow
        void ribbon(float x, float y, float rw, float rh, glm::vec4 c, glm::vec4 ink, float scale, const std::string& s);   // slanted headline, centred on x
        void bar(float x, float y, float rw, float rh, float part, glm::vec4 c, float mark = -1.0f); // part and mark: 0..1
        void label(float x, float y, float scale, glm::vec4 c, const std::string& s);               // text on dark glass, centred on x
        // A sign over something in the world: the first line is its name. part >= 0 adds a bar, dot.a > 0 a coloured dot.
        void world_label(glm::vec3 where, float scale, glm::vec4 c, const std::string& s, float part = -1.0f, glm::vec4 dot = glm::vec4(0));

        glm::vec2 busy{0.0f};             // corner of the order slip: no signs up there
    };
}
