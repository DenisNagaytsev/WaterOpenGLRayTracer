#pragma once
#include "Vec3.h"

class WaterSurface {
public:
    float time;
    float waveScale;

    WaterSurface(float t = 0.0f, float ws = 1.0f) : time(t), waveScale(ws) {}

    float waveHeight(float x, float z) const {
        float h = 0.0f;
        h += 0.15f * std::sin(x * 1.5f + time * 1.2f);
        h += 0.10f * std::sin(z * 2.3f + time * 0.9f);
        h += 0.05f * std::sin((x + z) * 3.1f + time * 1.5f);
        return h * waveScale;
    }

    Vec3 normalAt(float x, float z) const {
        float e = 0.05f;
        float hL = waveHeight(x - e, z);
        float hR = waveHeight(x + e, z);
        float hD = waveHeight(x, z - e);
        float hU = waveHeight(x, z + e);
        float dx = (hR - hL) / (2 * e);
        float dz = (hU - hD) / (2 * e);
        return Vec3(-dx, 1.0f, -dz).normalize();
    }

    float caustic(float x, float z) const {
        float c = 0.0f;
        for (int i = 0; i < 3; i++) {
            float ti = time * (0.5f + i * 0.3f);
            float px = x * 8.0f + std::sin(ti) * 0.3f;
            float pz = z * 8.0f + std::cos(ti) * 0.3f;
            c += std::sin(px * 3.0f + ti) * std::cos(pz * 2.5f - ti);
        }
        return std::pow(std::abs(c), 2.0f) * 0.5f + 0.5f;
    }
};