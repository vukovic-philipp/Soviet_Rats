#pragma once
// Little-endian, bounds-checked serialisation (INV-4). A Reader never reads past its buffer: after the
// first failure it returns zeros and ok() stays false.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace rats::wire {
    struct Writer {
        std::vector<uint8_t> data;

        template <class T> void raw(T v) {
            const size_t at = data.size();
            data.resize(at + sizeof(T));
            std::memcpy(data.data() + at, &v, sizeof(T));
        }
        void u8(uint8_t v) { raw(v); }
        void u16(uint16_t v) { raw(v); }
        void u32(uint32_t v) { raw(v); }
        void i32(int32_t v) { raw(v); }
        void f32(float v) { raw(v); }
        void i16(float v, float scale) { raw(int16_t(std::lround(std::clamp(v * scale, -32767.0f, 32767.0f)))); }
        void unit(float v) { u8(uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f))); }
        void vec(glm::vec3 v) { f32(v.x); f32(v.y); f32(v.z); }
        void qvec(glm::vec3 v) { i16(v.x, 300); i16(v.y, 300); i16(v.z, 300); }   // +-109 m, 3 mm
        void quat(glm::quat q) { i16(q.w, 32767); i16(q.x, 32767); i16(q.y, 32767); i16(q.z, 32767); }
        void str(const char* s) {
            const size_t n = std::min<size_t>(std::strlen(s), 255);
            u8(uint8_t(n));
            data.insert(data.end(), s, s + n);
        }
    };

    struct Reader {
        const uint8_t* p;
        size_t left;
        bool good = true;

        Reader(const uint8_t* data, size_t size) : p(data), left(size) {}
        bool ok() const { return good; }

        template <class T> T raw() {
            T v{};
            if (left < sizeof(T)) { good = false; left = 0; return v; }
            std::memcpy(&v, p, sizeof(T));
            p += sizeof(T);
            left -= sizeof(T);
            return v;
        }
        uint8_t u8() { return raw<uint8_t>(); }
        uint16_t u16() { return raw<uint16_t>(); }
        uint32_t u32() { return raw<uint32_t>(); }
        int32_t i32() { return raw<int32_t>(); }
        float f32() {
            const float v = raw<float>();
            if (std::isfinite(v)) return v;
            good = false;
            return 0.0f;
        }
        float i16(float scale) { return float(raw<int16_t>()) / scale; }
        float unit() { return float(u8()) / 255.0f; }
        glm::vec3 vec() { const float x = f32(), y = f32(), z = f32(); return {x, y, z}; }
        glm::vec3 qvec() { const float x = i16(300), y = i16(300), z = i16(300); return {x, y, z}; }
        glm::quat quat() {
            const float w = i16(32767), x = i16(32767), y = i16(32767), z = i16(32767);
            const glm::quat q(w, x, y, z);
            return glm::length(q) > 0.5f ? glm::normalize(q) : glm::quat(1, 0, 0, 0);
        }
        std::string str() {
            const size_t n = u8();
            if (left < n) { good = false; left = 0; return {}; }
            std::string s(reinterpret_cast<const char*>(p), n);
            p += n;
            left -= n;
            return s;
        }
    };
}
