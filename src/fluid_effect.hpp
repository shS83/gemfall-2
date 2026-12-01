#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
// Adapted from shS83/Smoke/fire_smoke_cpp v1.2 (CPU fluid solver).
// SDL3 compositing replaces the original standalone OpenGL fragment pass.
namespace gemfluid {
constexpr int W = 192, H = 144, N = W * H;
constexpr float pi = 3.14159265358979323846f;
constexpr int pressureIterations = 16;
constexpr float maxFuel = 2.0f, maxTemp = 3.2f;
float clamp(float v, float low, float high) {
    return std::clamp(v, low, high);
}
int ix(int x, int y) {
    return y * W + x;
}

struct Field {
    std::vector<float> v;
    Field() : v(N, 0.0f) {
    }
    float &at(int x, int y) {
        return v[ix(x, y)];
    }
    float at(int x, int y) const {
        return v[ix(x, y)];
    }
    void clear() {
        std::fill(v.begin(), v.end(), 0.0f);
    }
};

float bilinear(const Field &f, float x, float y) {
    x = clamp(x, 0.f, W - 1.001f);
    y = clamp(y, 0.f, H - 1.001f);
    const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
    const int x1 = std::min(x0 + 1, W - 1), y1 = std::min(y0 + 1, H - 1);
    const float sx = x - static_cast<float>(x0), sy = y - static_cast<float>(y0);
    return (1.f - sy) * ((1.f - sx) * f.at(x0, y0) + sx * f.at(x1, y0)) +
           sy * ((1.f - sx) * f.at(x0, y1) + sx * f.at(x1, y1));
}

void advect(Field &target, const Field &source, const Field &vx, const Field &vy, float dt) {
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            int k = ix(x, y);
            target.v[k] = bilinear(source, x - vx.v[k] * dt, y - vy.v[k] * dt);
        }
}

float blob(float x, float y, float cx, float cy, float rx, float ry) {
    float dx = (x - cx) / rx, dy = (y - cy) / ry;
    return std::exp(-2.f * (dx * dx + dy * dy));
}

struct Simulation {
    Field density, temp, fuel, burn, vx, vy, divergence, pressure, tmpPressure;
    Field curl, gradX, gradY, oldVx, oldVy, tempField;
    float elapsed = 0.f, divergenceRms = 0.f, curlRms = 0.f;
    float intensity = 1.f;
    std::vector<float> obstacle = std::vector<float>(N, 0.f);
    bool obstacleEnabled = false;
    bool showFire = true;
    int debugMode = 0;

    void reset() {
        for (Field *f : {&density, &temp, &fuel, &burn, &vx, &vy, &divergence, &pressure,
                         &tmpPressure, &curl, &gradX, &gradY, &oldVx, &oldVy})
            f->clear();
        elapsed = divergenceRms = curlRms = 0.f;
    }

    // One finite circular pulse, never a continuously burning source.
    void ignitePolygon(const std::vector<SDL_FPoint> &poly, float px, float py, float radius) {
        if (poly.size() < 3 || radius <= 0)
            return;
        float minx = poly[0].x, maxx = minx, miny = poly[0].y, maxy = miny;
        for (auto p : poly) {
            minx = std::min(minx, p.x);
            maxx = std::max(maxx, p.x);
            miny = std::min(miny, p.y);
            maxy = std::max(maxy, p.y);
        }
        auto inside = [&](float x, float y) {
            bool result = false;
            for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
                auto a = poly[i], b = poly[j];
                if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
                    result = !result;
            }
            return result;
        };
        for (int y = std::max(1, int(miny * H / 768.f) - 1);
             y < std::min(H - 1, int(maxy * H / 768.f) + 2); ++y)
            for (int x = std::max(1, int(minx * W / 1024.f) - 1);
                 x < std::min(W - 1, int(maxx * W / 1024.f) + 2); ++x) {
                float q = 0;
                for (float oy : {-.375f, -.125f, .125f, .375f})
                    for (float ox : {-.375f, -.125f, .125f, .375f})
                        if (inside((x + ox) * 1024.f / W, (y + oy) * 768.f / H))
                            q += 1.f / 16;
                if (q <= 0)
                    continue;
                int k = ix(x, y);
                float dx = (x * 1024.f / W - px) / radius, dy = (y * 768.f / H - py) / radius;
                temp.v[k] = std::min(maxTemp, temp.v[k] + 3.2f * q);
                fuel.v[k] = std::min(maxFuel, fuel.v[k] + 1.35f * q);
                density.v[k] = std::min(4.f, density.v[k] + .9f * q);
                burn.v[k] = std::max(burn.v[k], 1.6f * q);
                vx.v[k] += dx * q * 3.f;
                vy.v[k] -= q * (5.f - dy * 2.f);
            }
    }

    void combust(float dt) {
        for (int k = 0; k < N; ++k) {
            float ignition = clamp((temp.v[k] - 0.32f) / (1.f - 0.32f), 0.f, 1.f);
            float burned = std::min(fuel.v[k], fuel.v[k] * ignition * 2.2f * dt);
            fuel.v[k] -= burned;
            temp.v[k] = std::min(maxTemp, temp.v[k] + burned * 1.15f);
            density.v[k] += burned * 0.92f; // v0.8.2: 0.38
            burn.v[k] = dt > 0 ? burned / dt : 0.f;
        }
    }

    void velocityBoundaries() {
        for (int y = 0; y < H; ++y) {
            vx.at(0, y) = vx.at(W - 1, y) = 0.f;
            vy.at(0, y) = vy.at(1, y);
            vy.at(W - 1, y) = vy.at(W - 2, y);
        }
        for (int x = 0; x < W; ++x) {
            vy.at(x, H - 1) = 0.f;
            vx.at(x, H - 1) = vx.at(x, H - 2);
            vx.at(x, 0) = vx.at(x, 1);
            vy.at(x, 0) = std::min(vy.at(x, 1), 0.f);
        }
        if (obstacleEnabled)
            for (int k = 0; k < N; ++k)
                if (obstacle[k] > .30f) {
                    vx.v[k] = vy.v[k] = 0.f;
                }
    }

    static void pressureBoundaries(Field &p) {
        for (int y = 0; y < H; ++y) {
            p.at(0, y) = p.at(1, y);
            p.at(W - 1, y) = p.at(W - 2, y);
        }
        for (int x = 0; x < W; ++x) {
            p.at(x, 0) = p.at(x, 1);
            p.at(x, H - 1) = p.at(x, H - 2);
        }
    }

    void calcDivergence() {
        divergence.clear();
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x)
                divergence.at(x, y) =
                    .5f * (vx.at(x + 1, y) - vx.at(x - 1, y) + vy.at(x, y + 1) - vy.at(x, y - 1));
        if (obstacleEnabled)
            for (int k = 0; k < N; ++k)
                if (obstacle[k] > .30f)
                    divergence.v[k] = 0.f;
    }

    void project() {
        velocityBoundaries();
        calcDivergence();
        pressure.clear();
        tmpPressure.clear();
        Field *p = &pressure, *out = &tmpPressure;
        for (int it = 0; it < pressureIterations; ++it) {
            for (int y = 1; y < H - 1; ++y)
                for (int x = 1; x < W - 1; ++x) {
                    int k = ix(x, y);
                    if (obstacleEnabled && obstacle[k] > .30f) {
                        out->v[k] = 0.f;
                        continue;
                    }
                    auto neighbor = [&](int nx, int ny) {
                        return (obstacleEnabled && obstacle[ix(nx, ny)] > .30f) ? p->at(x, y)
                                                                                : p->at(nx, ny);
                    };
                    out->at(x, y) =
                        .25f * (neighbor(x - 1, y) + neighbor(x + 1, y) + neighbor(x, y - 1) +
                                neighbor(x, y + 1) - divergence.at(x, y));
                }
            pressureBoundaries(*out);
            std::swap(p, out);
        }
        if (p != &pressure)
            pressure.v = p->v;
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x) {
                vx.at(x, y) -= .5f * (pressure.at(x + 1, y) - pressure.at(x - 1, y));
                vy.at(x, y) -= .5f * (pressure.at(x, y + 1) - pressure.at(x, y - 1));
            }
        velocityBoundaries();
        calcDivergence();
        double sum = 0;
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x)
                sum += double(divergence.at(x, y)) * divergence.at(x, y);
        divergenceRms = std::sqrt(sum / ((W - 2) * (H - 2)));
    }

    void vorticity(float dt) {
        curl.clear();
        gradX.clear();
        gradY.clear();
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x)
                curl.at(x, y) =
                    .5f * (vy.at(x + 1, y) - vy.at(x - 1, y) - vx.at(x, y + 1) + vx.at(x, y - 1));
        double sum = 0;
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x) {
                float c = curl.at(x, y);
                sum += double(c) * c;
                gradX.at(x, y) = .5f * (std::abs(curl.at(x + 1, y)) - std::abs(curl.at(x - 1, y)));
                gradY.at(x, y) = .5f * (std::abs(curl.at(x, y + 1)) - std::abs(curl.at(x, y - 1)));
            }
        curlRms = std::sqrt(sum / ((W - 2) * (H - 2)));
        for (int k = 0; k < N; ++k) {
            float inv = 1.f / (std::hypot(gradX.v[k], gradY.v[k]) + 1.e-5f);
            float nx = gradX.v[k] * inv, ny = gradY.v[k] * inv;
            float activity = clamp(.12f + density.v[k] * .55f + fuel.v[k] * .33f, .12f, 1.f);
            vx.v[k] += clamp(ny * curl.v[k] * 22.f, -80.f, 80.f) * activity * dt;
            vy.v[k] += clamp(-nx * curl.v[k] * 22.f, -80.f, 80.f) * activity * dt;
        }
    }

    void step(float dt) {
        elapsed += dt;
        combust(dt);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                int k = ix(x, y);
                vy.v[k] -= (temp.v[k] * 15.f + density.v[k] * 9.f) * dt;
                vx.v[k] += std::sin(y * .073f + elapsed * .61f) *
                           (density.v[k] + fuel.v[k] * .45f) * dt * .30f;
            }
        oldVx.v = vx.v;
        oldVy.v = vy.v;
        advect(vx, oldVx, oldVx, oldVy, dt);
        advect(vy, oldVy, oldVx, oldVy, dt);
        vorticity(dt);
        project();
        for (Field *f : {&density, &temp, &fuel, &burn}) {
            tempField.v = f->v;
            advect(*f, tempField, vx, vy, dt);
        }
        if (obstacleEnabled) {
            for (int k = 0; k < N; ++k)
                if (obstacle[k] > .30f) {
                    density.v[k] = temp.v[k] = fuel.v[k] = burn.v[k] = 0.f;
                    vx.v[k] = vy.v[k] = 0.f;
                }
        }
        const float densityDecay = std::exp2(-dt / 1.25f);
        const float heatDecay = std::exp2(-dt / .62f);
        const float fuelDecay = std::exp2(-dt / 1.1f);
        for (int k = 0; k < N; ++k) {
            vx.v[k] *= .992f;
            vy.v[k] *= .992f;
            // Half-lives in seconds at any simulation step size.
            density.v[k] = clamp(density.v[k] * densityDecay, 0.f, 4.f);
            temp.v[k] = clamp(temp.v[k] * heatDecay, 0.f, maxTemp);
            fuel.v[k] = clamp(fuel.v[k] * fuelDecay, 0.f, maxFuel);
            burn.v[k] *= .96f;
        }
        for (int x = 0; x < W; ++x) {
            density.at(x, H - 1) *= .80f;
            temp.at(x, H - 1) *= .84f;
            fuel.at(x, H - 1) *= .82f;
        }
    }
};

class Effect {
    Simulation sim;
    SDL_Texture *texture{};
    std::vector<std::uint8_t> pixels = std::vector<std::uint8_t>(N * 4);
    float remaining = 0, accumulator = 0;
    bool dirty = false;
    static float sat(float x) {
        return std::clamp(x, 0.f, 1.f);
    }
    void upload() {
        if (!texture)
            return;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                int k = ix(x, y);
                float d = sim.density.v[k], t = sim.temp.v[k], f = sim.fuel.v[k], b = sim.burn.v[k];
                // Same temperature/fuel/burn mapping as the Smoke shader,
                // with a transparent background and density-gradient lighting.
                float heat = sat((t - .18f) / (3.2f - .18f));
                float flame = sat(heat * sat(f / .9f * .72f + b / 1.6f * .68f) * 3.2f);
                float h = sat(heat * .98f + sat(b / 1.6f) * .14f);
                float red = sat(h * 4.6f), green = sat((h - .30f) * 1.75f),
                      blue = sat((h - .79f) * 3.8f);
                float gx = .5f * (sim.density.at(std::min(x + 1, W - 1), y) -
                                  sim.density.at(std::max(x - 1, 0), y));
                float gy = .5f * (sim.density.at(x, std::min(y + 1, H - 1)) -
                                  sim.density.at(x, std::max(y - 1, 0)));
                float lit = sat(.48f + (-gx * .72f - gy * .58f) * .9f);
                float sa = sat(1.f - std::exp(-d * 2.7f)) * .82f;
                float fa = sat(flame * 2.2f);
                float alpha = fa + sa * (1 - fa);
                float gray = .32f + .48f * lit;
                auto byte = [](float v) {
                    return std::uint8_t(std::clamp(v, 0.f, 1.f) * 255.f + .5f);
                };
                float inv = alpha > 1e-5f ? 1.f / alpha : 0.f;
                pixels[k * 4] = byte((red * fa + gray * sa * (1 - fa)) * inv);
                pixels[k * 4 + 1] = byte((green * fa + gray * sa * (1 - fa)) * inv);
                pixels[k * 4 + 2] = byte((blue * fa + (gray + .035f) * sa * (1 - fa)) * inv);
                pixels[k * 4 + 3] = byte(alpha);
            }
        SDL_UpdateTexture(texture, nullptr, pixels.data(), W * 4);
        dirty = false;
    }

  public:
    bool init(SDL_Renderer *renderer) {
        texture =
            SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, W, H);
        if (!texture)
            return false;
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
        return true;
    }
    void clear() {
        sim.reset();
        remaining = accumulator = 0;
        dirty = false;
    }
    void destroy() {
        if (texture)
            SDL_DestroyTexture(texture);
        texture = nullptr;
    }
    void ignitePolygon(const std::vector<SDL_FPoint> &poly, float x, float y, float radius) {
        if (!texture || poly.size() < 3)
            return;
        if (remaining <= 0)
            sim.reset();
        sim.ignitePolygon(poly, x, y, radius);
        remaining = 3.8f;
        dirty = true;
    }
    void update(float dt) {
        if (!texture || remaining <= 0)
            return;
        remaining -= dt;
        if (remaining <= 0) {
            clear();
            return;
        }
        accumulator += dt;
        constexpr float step = 1.f / 60.f;
        while (accumulator >= step) {
            sim.step(step);
            accumulator -= step;
            dirty = true;
        }
    }
    void draw(SDL_Renderer *renderer) {
        if (!texture || remaining <= 0)
            return;
        if (dirty)
            upload();
        SDL_SetTextureAlphaModFloat(texture, std::min(1.f, remaining * 2.f));
        SDL_FRect dst{0, 0, 1024, 768};
        SDL_RenderTexture(renderer, texture, nullptr, &dst);
    }
};
} // namespace gemfluid
