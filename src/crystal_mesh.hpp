#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace crystal {
struct V {
    float x, y, z;
};
inline V operator+(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V operator-(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V operator*(V a, float b) {
    return {a.x * b, a.y * b, a.z * b};
}
inline float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline V norm(V a) {
    return a * (1.f / std::sqrt(std::max(1.e-10f, dot(a, a))));
}
struct Face {
    V a, b, c;
};
constexpr float pi = 3.14159265359f;
// Keep every gem's outer dimensions equal while allowing different facet cuts.
constexpr float sharedCrownHeight = 0.42f;
constexpr float sharedPavilionDepth = 0.72f;
constexpr float sharedModelAspect = 1.0f;
struct GemStyle {
    std::uint32_t seed{};
    int modelIndex{};
    float crownHeight{}, pavilionDepth{};
    float wobblePhase{}, wobbleSpeed{}, yawOffset{};
};
struct Model {
    int facets{};
    std::vector<Face> faces;
};
using Pool = std::array<Model, 16>;
inline float random01(std::mt19937 &rng) {
    return std::generate_canonical<float, 24>(rng);
}
inline GemStyle makeStyle(std::mt19937 &rng) {
    return {static_cast<std::uint32_t>(rng()),
            int(rng() % 16),
            sharedCrownHeight,
            sharedPavilionDepth,
            random01(rng) * 2 * pi,
            .65f + random01(rng) * .75f,
            random01(rng) * 2 * pi};
}
inline Pool makePool(std::mt19937 &rng) {
    Pool pool;
    for (int k = 0; k < 16; ++k) {
        auto &model = pool[k];
        int n = 6 + k % 5;
        model.facets = n;
        float tableRadius = .38f + random01(rng) * .28f;
        float angleOffset = random01(rng) * 2 * pi;
        std::vector<V> table(n), girdle(n);
        for (int i = 0; i < n; ++i) {
            float a = angleOffset + 2 * pi * i / n;
            girdle[i] = {std::cos(a) * sharedModelAspect, std::sin(a) * sharedModelAspect, 0};
            table[i] = {tableRadius * std::cos(a) * sharedModelAspect,
                        tableRadius * std::sin(a) * sharedModelAspect, 1};
        }
        auto add = [&](V a, V b, V c) {
            if (dot(cross(b - a, c - a), a + b + c) < 0)
                std::swap(b, c);
            model.faces.push_back({a, b, c});
        };
        for (int i = 0; i < n; ++i) {
            int j = (i + 1) % n;
            add({0, 0, 1}, table[i], table[j]);
            add(table[i], girdle[i], girdle[j]);
            add(table[i], girdle[j], table[j]);
            add(girdle[i], {0, 0, -1}, girdle[j]);
        }
    }
    std::shuffle(pool.begin(), pool.end(), rng);
    return pool;
}
struct Pose {
    float x, y, radius, sx, cx, sy, cy, sz, cz;
    GemStyle style;
    Pose(float x_, float y_, float r, float time, const GemStyle &s)
        : x(x_), y(y_), radius(r), style(s) {
        float ax = .23f * std::sin(time * (.70f + s.wobbleSpeed) + s.wobblePhase);
        float ay = .30f * std::sin(time * (.52f + s.wobbleSpeed * .8f) + s.wobblePhase * 1.3f);
        float az = s.yawOffset + .12f * std::sin(time * .40f + s.wobblePhase * .6f);
        sx = std::sin(ax);
        cx = std::cos(ax);
        sy = std::sin(ay);
        cy = std::cos(ay);
        sz = std::sin(az);
        cz = std::cos(az);
    }
    V rotate(V p) const {
        p.z *= p.z >= 0 ? style.crownHeight : style.pavilionDepth;
        V q{p.x, p.y * cx - p.z * sx, p.y * sx + p.z * cx};
        V t{q.x * cy + q.z * sy, q.y, -q.x * sy + q.z * cy};
        return {t.x * cz - t.y * sz, t.x * sz + t.y * cz, t.z};
    }
    SDL_FPoint project(V p) const {
        float k = 3.8f / (3.8f - p.z);
        return {x + p.x * radius * k, y + p.y * radius * k};
    }
};
inline std::vector<SDL_FPoint> silhouette(const Model &model, const Pose &pose) {
    std::vector<SDL_FPoint> points, hull;
    for (auto &f : model.faces)
        for (auto p : {f.a, f.b, f.c})
            points.push_back(pose.project(pose.rotate(p)));
    std::sort(points.begin(), points.end(), [](auto a, auto b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });
    auto turn = [](auto a, auto b, auto c) {
        return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    };
    for (auto p : points) {
        while (hull.size() >= 2 && turn(hull[hull.size() - 2], hull.back(), p) <= 0)
            hull.pop_back();
        hull.push_back(p);
    }
    auto lower = hull.size();
    for (auto it = points.rbegin() + 1; it != points.rend(); ++it) {
        while (hull.size() > lower && turn(hull[hull.size() - 2], hull.back(), *it) <= 0)
            hull.pop_back();
        hull.push_back(*it);
    }
    if (!hull.empty())
        hull.pop_back();
    return hull;
}
inline void append(std::vector<SDL_Vertex> &out, const Model &model, const Pose &pose,
                   SDL_FColor base, float alpha, bool clearCrystal = false) {
    auto rotate = [&](V p) {
        return pose.rotate(p);
    };
    auto project = [&](V p) {
        return pose.project(p);
    };
    V light = norm({-.55f, -.65f, 1.f}), light2 = norm({.8f, .3f, .6f});
    auto sat = [](float v) {
        return std::clamp(v, 0.f, 1.f);
    };
    struct Tri {
        SDL_FPoint a, b, c;
        SDL_FColor color;
        float depth;
    };
    std::vector<Tri> triangles;
    triangles.reserve(model.faces.size());
    for (const auto &f : model.faces) {
        V a = rotate(f.a), b = rotate(f.b), c = rotate(f.c), n = norm(cross(b - a, c - a));
        V mid = (a + b + c) * (1.f / 3), view = norm(V{0, 0, 3.8f} - mid);
        float facing = dot(n, view);
        bool back = facing < 0;
        if (back)
            n = n * (-1.f);
        facing = std::abs(facing);
        float diffuse = std::max(0.f, dot(n, light));
        float spec = std::pow(std::max(0.f, dot(n, norm(light + view))), 34.f);
        float spec2 = std::pow(std::max(0.f, dot(n, norm(light2 + view))), 17.f);
        V reflection = n * (2 * facing) - view;
        // Analytic environment: cool overhead strip, violet side light and dark floor.
        float strip = std::exp(-std::pow((reflection.y + .46f) * 4.2f, 2.f)) * .48f;
        float fresnel = std::pow(1 - sat(facing), 3.f);
        float brightness = .24f + .77f * diffuse + .15f * std::max(0.f, dot(n, light2));
        float sparkle = .9f * spec + .32f * spec2;
        // Red and cyan: lower body opacity, retain sharp surface reflections.
        const float bodyOpacity = clearCrystal ? (back ? .15f : .26f) : (back ? .24f : .40f);
        float opacity = std::min(alpha, alpha * (bodyOpacity + .24f * fresnel + .30f * spec));
        SDL_FColor color{sat(base.r * brightness + sparkle + strip * .30f + fresnel * .14f),
                         sat(base.g * brightness + sparkle + strip * .47f + fresnel * .23f),
                         sat(base.b * brightness + sparkle + strip * .69f + fresnel * .38f),
                         opacity};
        triangles.push_back({project(a), project(b), project(c), color, mid.z});
    }
    std::sort(triangles.begin(), triangles.end(), [](const auto &a, const auto &b) {
        return a.depth < b.depth;
    });
    for (const auto &t : triangles) {
        out.push_back({t.a, t.color, {}});
        out.push_back({t.b, t.color, {}});
        out.push_back({t.c, t.color, {}});
    }
}
} // namespace crystal
