#pragma once

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <vector>

namespace gempoof {

constexpr float pi = 3.14159265358979323846f;
constexpr std::size_t maxParticles = 8192;

struct Puff {
    float x;
    float y;
    float velocityX;
    float velocityY;
    float age;
    float lifetime;
    float size;
    float lift;
    float brightness;
};

class Effect {
  public:
    Effect() {
        puffs.reserve(2048);
        vertices.reserve(8192);
        indices.reserve(12288);
    }

    void addSmoke(float x, float y, std::mt19937 &random) {
        constexpr int smokeParticlesPerGem = 45;

        std::uniform_real_distribution<float> unit(0.0f, 1.0f);

        for (int i = 0; i < smokeParticlesPerGem; ++i) {
            if (puffs.size() >= maxParticles) {
                break;
            }

            const float angle = unit(random) * 2.0f * pi;
            const float speed = 80.0f + unit(random) * 50.0f;
            const float lifetime = 0.9f + unit(random) * 0.9f;
            const float size = 14.0f + unit(random) * 8.0f;
            const float lift = 140.0f + unit(random) * 140.0f;
            const float brightness = 0.76f + unit(random) * 0.22f;

            puffs.push_back({
                x,
                y,
                std::cos(angle) * speed,
                std::sin(angle) * speed - 35.0f,
                0.0f,
                lifetime,
                size,
                lift,
                brightness,
            });
        }
    }

    void update(float deltaTime) {
        for (Puff &puff : puffs) {
            puff.age += deltaTime;
            puff.x += puff.velocityX * deltaTime;
            puff.y += puff.velocityY * deltaTime;
            puff.velocityY -= puff.lift * deltaTime;
        }

        std::erase_if(puffs, [](const Puff &puff) {
            return puff.age >= puff.lifetime;
        });
    }

    void draw(SDL_Renderer *renderer, SDL_Texture *puffTexture) {
        if (puffs.empty() || !puffTexture) {
            return;
        }

        vertices.clear();
        indices.clear();

        for (const Puff &puff : puffs) {
            appendQuad(puff);
        }

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetTextureBlendMode(puffTexture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorModFloat(puffTexture, 1.0f, 1.0f, 1.0f);
        SDL_SetTextureAlphaModFloat(puffTexture, 1.0f);

        SDL_RenderGeometry(renderer, puffTexture, vertices.data(),
                           static_cast<int>(vertices.size()), indices.data(),
                           static_cast<int>(indices.size()));
    }

    void clear() {
        puffs.clear();
    }

  private:
    std::vector<Puff> puffs;
    std::vector<SDL_Vertex> vertices;
    std::vector<int> indices;

    void appendQuad(const Puff &puff) {
        const float progress = std::clamp(puff.age / puff.lifetime, 0.0f, 1.0f);
        const float halfSize = puff.size * (0.75f + progress * 0.45f);
        const float remainingLife = 1.0f - progress;
        const float alpha = puff.brightness * remainingLife * remainingLife * 0.78f;
        const SDL_FColor tint{
            0.72f + puff.brightness * 0.18f,
            0.76f + puff.brightness * 0.16f,
            0.82f + puff.brightness * 0.12f,
            alpha,
        };

        const int firstVertex = static_cast<int>(vertices.size());

        vertices.push_back({{puff.x - halfSize, puff.y - halfSize}, tint, {0.0f, 0.0f}});
        vertices.push_back({{puff.x + halfSize, puff.y - halfSize}, tint, {1.0f, 0.0f}});
        vertices.push_back({{puff.x + halfSize, puff.y + halfSize}, tint, {1.0f, 1.0f}});
        vertices.push_back({{puff.x - halfSize, puff.y + halfSize}, tint, {0.0f, 1.0f}});

        indices.push_back(firstVertex);
        indices.push_back(firstVertex + 1);
        indices.push_back(firstVertex + 2);
        indices.push_back(firstVertex);
        indices.push_back(firstVertex + 2);
        indices.push_back(firstVertex + 3);
    }
};

} // namespace gempoof
