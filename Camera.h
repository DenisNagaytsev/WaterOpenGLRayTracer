#pragma once
#include "Vec3.h"

class Camera {
public:
    Vec3 position;
    Vec3 target;
    Vec3 up;
    float fov;
    float aspect;

    Camera(const Vec3& pos, const Vec3& tgt, const Vec3& up, float fovDeg, float aspect)
        : position(pos), target(tgt), up(up), fov(fovDeg), aspect(aspect) {}

    void getBasis(Vec3& f, Vec3& s, Vec3& u) const {
        f = (target - position).normalize();
        s = f.cross(up).normalize();
        u = s.cross(f);
    }
};