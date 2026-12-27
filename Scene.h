#pragma once
#include "Vec3.h"
#include "WaterSurface.h"
#include <vector>

struct Sphere {
    Vec3 center;
    float radius;
    Vec3 color;
    bool underwater;
};

struct Box {
    Vec3 center;
    Vec3 half;
    Vec3 color;
    bool underwater;
};

class Scene {
public:
    std::vector<Sphere> spheres;
    std::vector<Box> boxes;
    Vec3 lightDir;
    WaterSurface water;
    Vec3 cameraPos;

    Scene() : lightDir(Vec3(0.5f, 1.0f, 0.3f)), water(1.5f, 1.0f), cameraPos(0.0f, 3.0f, 8.0f) {
        // Над водой
        spheres.push_back({Vec3(-2.0f, 0.5f, -2.0f), 0.5f, Vec3(0.8f, 0.3f, 0.2f), false});
        boxes.push_back({Vec3(2.0f, 0.5f, 1.0f), Vec3(0.5f, 0.5f, 0.5f), Vec3(0.2f, 0.8f, 0.3f), false});
        // Под водой
        spheres.push_back({Vec3(0.0f, -1.5f, 0.0f), 0.5f, Vec3(0.2f, 0.4f, 0.8f), true});
        boxes.push_back({Vec3(1.5f, -1.8f, -1.5f), Vec3(0.5f, 0.5f, 0.5f), Vec3(0.8f, 0.8f, 0.2f), true});
    }
};