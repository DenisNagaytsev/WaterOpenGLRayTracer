#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <iostream>
#include <vector>
#include <cmath>
#include <string>

#include "Shader.h"
#include "Camera.h"
#include "Scene.h"
#include "WaterSurface.h"
#include "Vec3.h"

// ============================================================
// GLSL ШЕЙДЕРЫ
// ============================================================
const char* VS_SRC = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
out vec2 vUV;
void main() {
    vUV = aPos * 0.5 + 0.5;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

const char* FS_SRC = R"(
#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform vec3 cameraPos;
uniform vec3 cameraDir;
uniform vec3 cameraRight;
uniform vec3 cameraUp;
uniform float fov;
uniform float aspect;
uniform float time;
uniform vec3 lightDir;

struct Sphere {
    vec3 center;
    float radius;
    vec3 color;
    int underwater;
};
struct Box {
    vec3 center;
    vec3 halfSize;
    vec3 color;
    int underwater;
};

uniform Sphere spheres[2];
uniform Box boxes[2];
uniform int numSpheres;
uniform int numBoxes;

const float WATER_LEVEL = 0.0;
const float FLOOR_LEVEL = -2.5;

// ------------------------------------------------------------
// Волны
// ------------------------------------------------------------
float waveHeight(vec2 p) {
    float h = 0.0;
    h += 0.15 * sin(p.x * 1.5 + time * 1.2);
    h += 0.10 * sin(p.y * 2.3 + time * 0.9);
    h += 0.05 * sin((p.x + p.y) * 3.1 + time * 1.5);
    return h;
}

vec3 waveNormal(vec2 p) {
    float e = 0.05;
    float hL = waveHeight(p - vec2(e, 0.0));
    float hR = waveHeight(p + vec2(e, 0.0));
    float hD = waveHeight(p - vec2(0.0, e));
    float hU = waveHeight(p + vec2(0.0, e));
    float dx = (hR - hL) / (2.0 * e);
    float dz = (hU - hD) / (2.0 * e);
    return normalize(vec3(-dx, 1.0, -dz));
}

float caustic(vec2 p) {
    float c = 0.0;
    for (int i = 0; i < 3; i++) {
        float ti = time * (0.5 + float(i) * 0.3);
        vec2 q = p * 8.0 + vec2(sin(ti), cos(ti)) * 0.3;
        c += sin(q.x * 3.0 + ti) * cos(q.y * 2.5 - ti);
    }
    return pow(abs(c), 2.0) * 0.5 + 0.5;
}

// ------------------------------------------------------------
// Пересечения
// ------------------------------------------------------------
bool intersectSphere(vec3 ro, vec3 rd, vec3 c, float r, out float t) {
    vec3 oc = ro - c;
    float b = dot(oc, rd);
    float cc = dot(oc, oc) - r * r;
    float disc = b * b - cc;
    if (disc < 0.0) return false;
    float sq = sqrt(disc);
    float t0 = -b - sq;
    float t1 = -b + sq;
    if (t0 > 1e-4) { t = t0; return true; }
    if (t1 > 1e-4) { t = t1; return true; }
    return false;
}

bool intersectBox(vec3 ro, vec3 rd, vec3 c, vec3 hs, out float t, out vec3 n) {
    vec3 mn = c - hs;
    vec3 mx = c + hs;
    vec3 inv = 1.0 / rd;
    vec3 t0 = (mn - ro) * inv;
    vec3 t1 = (mx - ro) * inv;
    vec3 tmin = min(t0, t1);
    vec3 tmax = max(t0, t1);
    float tNear = max(max(tmin.x, tmin.y), tmin.z);
    float tFar = min(min(tmax.x, tmax.y), tmax.z);
    if (tNear > tFar || tFar < 1e-4) return false;
    t = tNear > 1e-4 ? tNear : tFar;
    vec3 p = ro + rd * t;
    vec3 d = (p - c) / hs;
    if (abs(d.x) > abs(d.y) && abs(d.x) > abs(d.z))
        n = vec3(sign(d.x), 0, 0);
    else if (abs(d.y) > abs(d.z))
        n = vec3(0, sign(d.y), 0);
    else
        n = vec3(0, 0, sign(d.z));
    return true;
}

bool intersectWater(vec3 ro, vec3 rd, out float t) {
    float t0 = 0.1, t1 = 50.0;
    for (int i = 0; i < 30; i++) {
        float mid = 0.5 * (t0 + t1);
        vec3 p = ro + rd * mid;
        float f = p.y - waveHeight(p.xz);
        vec3 p0 = ro + rd * t0;
        float f0 = p0.y - waveHeight(p0.xz);
        if (f0 * f <= 0.0) t1 = mid; else t0 = mid;
    }
    t = 0.5 * (t0 + t1);
    return true;
}

// Пересечение с дном (плоскость y = FLOOR_LEVEL)
bool intersectFloor(vec3 ro, vec3 rd, out float t) {
    if (abs(rd.y) < 1e-6) return false;
    t = (FLOOR_LEVEL - ro.y) / rd.y;
    return t > 1e-4;
}

// ------------------------------------------------------------
// Небо
// ------------------------------------------------------------
vec3 sky(vec3 rd) {
    float t = 0.5 * (rd.y + 1.0);
    return mix(vec3(0.2, 0.2, 0.3), vec3(0.5, 0.7, 0.9), t);
}

// ------------------------------------------------------------
// Подводная трассировка (без рекурсии)
// Проверяет только сферы, кубы и дно.
// ------------------------------------------------------------
vec3 traceUnderwater(vec3 ro, vec3 rd) {
    float best = 1e9;
    int type = -1;
    int idx = -1;

    for (int i = 0; i < numSpheres; i++) {
        float th;
        if (intersectSphere(ro, rd, spheres[i].center, spheres[i].radius, th) && th < best) {
            best = th; type = 1; idx = i;
        }
    }
    for (int i = 0; i < numBoxes; i++) {
        float th; vec3 n;
        if (intersectBox(ro, rd, boxes[i].center, boxes[i].halfSize, th, n) && th < best) {
            best = th; type = 2; idx = i;
        }
    }
    float tf;
    if (intersectFloor(ro, rd, tf) && tf < best) {
        best = tf; type = 0;
    }

    if (type == -1) return vec3(0.02, 0.05, 0.1); // глубина

    vec3 hit = ro + rd * best;

    if (type == 0) {
        // Дно с каустикой
        float ca = caustic(hit.xz);
        vec3 floorColor = vec3(0.15, 0.25, 0.2);
        return floorColor * (0.5 + 0.8 * ca);
    }
    if (type == 1) {
        vec3 n = normalize(hit - spheres[idx].center);
        float diff = max(dot(n, normalize(-lightDir)), 0.0);
        vec3 c = spheres[idx].color * (0.3 + 0.7 * diff);
        float ca = caustic(hit.xz);
        c += vec3(0.3, 0.5, 0.6) * ca * 0.4;
        return c;
    }
    if (type == 2) {
        float th; vec3 n;
        intersectBox(ro, rd, boxes[idx].center, boxes[idx].halfSize, th, n);
        float diff = max(dot(n, normalize(-lightDir)), 0.0);
        vec3 c = boxes[idx].color * (0.3 + 0.7 * diff);
        float ca = caustic(hit.xz);
        c += vec3(0.3, 0.5, 0.6) * ca * 0.4;
        return c;
    }
    return vec3(0.0);
}

// ------------------------------------------------------------
// Основная трассировка
// ------------------------------------------------------------
vec3 trace(vec3 ro, vec3 rd) {
    float best = 1e9;
    int type = -1;
    int idx = -1;

    for (int i = 0; i < numSpheres; i++) {
        float th;
        if (intersectSphere(ro, rd, spheres[i].center, spheres[i].radius, th) && th < best) {
            best = th; type = 1; idx = i;
        }
    }
    for (int i = 0; i < numBoxes; i++) {
        float th; vec3 n;
        if (intersectBox(ro, rd, boxes[i].center, boxes[i].halfSize, th, n) && th < best) {
            best = th; type = 2; idx = i;
        }
    }
    float tw;
    if (intersectWater(ro, rd, tw) && tw < best) {
        best = tw; type = 0;
    }

    if (type == -1) return sky(rd);
    vec3 hit = ro + rd * best;

    if (type == 1) {
        vec3 n = normalize(hit - spheres[idx].center);
        float diff = max(dot(n, normalize(-lightDir)), 0.0);
        vec3 c = spheres[idx].color * (0.3 + 0.7 * diff);
        // Каустика только у подводных
        if (spheres[idx].underwater == 1) {
            float ca = caustic(hit.xz);
            c += vec3(0.3, 0.5, 0.6) * ca * 0.4;
        }
        return c;
    }
    if (type == 2) {
        float th; vec3 n;
        intersectBox(ro, rd, boxes[idx].center, boxes[idx].halfSize, th, n);
        float diff = max(dot(n, normalize(-lightDir)), 0.0);
        vec3 c = boxes[idx].color * (0.3 + 0.7 * diff);
        if (boxes[idx].underwater == 1) {
            float ca = caustic(hit.xz);
            c += vec3(0.3, 0.5, 0.6) * ca * 0.4;
        }
        return c;
    }

    // Вода
    vec3 n = waveNormal(hit.xz);
    vec3 I = rd;
    float cosi = -dot(I, n);
    float eta = 1.0 / 1.33;
    float fresnel = pow(1.0 - max(cosi, 0.0), 3.0);

    vec3 refl = reflect(I, n);
    vec3 refr = refract(I, n, eta);
    if (length(refr) < 0.01) refr = refl;

    // Отражение — небо
    vec3 reflColor = sky(refl);

    // Преломление — трассируем под водой (без рекурсии)
    vec3 refrColor = traceUnderwater(hit - n * 1e-3, refr);

    vec3 color = mix(refrColor, reflColor, fresnel);

    // Блики
    vec3 L = normalize(-lightDir);
    vec3 V = -rd;
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(n, H), 0.0), 64.0);
    color += vec3(1.0) * spec * 0.5;

    return color;
}

void main() {
    vec2 uv = vUV * 2.0 - 1.0;
    float scale = tan(radians(fov * 0.5));
    vec3 rd = normalize(cameraDir + cameraRight * uv.x * aspect * scale
                                  + cameraUp * uv.y * scale);
    vec3 color = trace(cameraPos, rd);
    color = pow(clamp(color, 0.0, 1.0), vec3(1.0 / 2.2));
    FragColor = vec4(color, 1.0);
}
)";

// ============================================================
// MAIN
// ============================================================
int main() {
    std::cout << "[1] glfwInit..." << std::endl;
    if (!glfwInit()) {
        std::cerr << "GLFW init failed\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    std::cout << "[2] glfwCreateWindow..." << std::endl;
    GLFWwindow* window = glfwCreateWindow(1000, 700, "Water OpenGL RayTracer", nullptr, nullptr);
    if (!window) {
        std::cerr << "Window creation failed (OpenGL 3.3 Core may not be supported)\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    std::cout << "[3] glewInit..." << std::endl;
    GLenum glewErr = glewInit();
    if (glewErr != GLEW_OK) {
        std::cerr << "GLEW init failed: " << glewGetErrorString(glewErr) << std::endl;
        glfwTerminate();
        return -1;
    }

    int w, h;
    glfwGetFramebufferSize(window, &w, &h);
    glViewport(0, 0, w, h);

    std::cout << "[4] shader.loadFromSource..." << std::endl;
    Shader shader;
    if (!shader.loadFromSource(VS_SRC, FS_SRC)) {
        std::cerr << "Shader load failed\n";
        glfwTerminate();
        return -1;
    }

    float quad[] = {
        -1, -1,  1, -1,  1,  1,
        -1, -1,  1,  1, -1,  1
    };
    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);

    Scene scene;
    Camera cam(scene.cameraPos, Vec3(0, -1, 0), Vec3(0, 1, 0), 60.0f, (float)w / h);

    std::cout << "[5] enter main loop..." << std::endl;

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float t = (float)now;

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        shader.use();

        Vec3 f, s, u;
        cam.getBasis(f, s, u);
        glUniform3f(shader.getUniform("cameraPos"), cam.position.x, cam.position.y, cam.position.z);
        glUniform3f(shader.getUniform("cameraDir"), f.x, f.y, f.z);
        glUniform3f(shader.getUniform("cameraRight"), s.x, s.y, s.z);
        glUniform3f(shader.getUniform("cameraUp"), u.x, u.y, u.z);
        glUniform1f(shader.getUniform("fov"), cam.fov);
        glUniform1f(shader.getUniform("aspect"), cam.aspect);
        glUniform1f(shader.getUniform("time"), t);
        glUniform3f(shader.getUniform("lightDir"), scene.lightDir.x, scene.lightDir.y, scene.lightDir.z);

        glUniform1i(shader.getUniform("numSpheres"), (int)scene.spheres.size());
        glUniform1i(shader.getUniform("numBoxes"), (int)scene.boxes.size());

        for (int i = 0; i < (int)scene.spheres.size(); i++) {
            std::string base = "spheres[" + std::to_string(i) + "].";
            glUniform3f(shader.getUniform((base + "center").c_str()),
                scene.spheres[i].center.x, scene.spheres[i].center.y, scene.spheres[i].center.z);
            glUniform1f(shader.getUniform((base + "radius").c_str()), scene.spheres[i].radius);
            glUniform3f(shader.getUniform((base + "color").c_str()),
                scene.spheres[i].color.x, scene.spheres[i].color.y, scene.spheres[i].color.z);
            glUniform1i(shader.getUniform((base + "underwater").c_str()), scene.spheres[i].underwater ? 1 : 0);
        }
        for (int i = 0; i < (int)scene.boxes.size(); i++) {
            std::string base = "boxes[" + std::to_string(i) + "].";
            glUniform3f(shader.getUniform((base + "center").c_str()),
                scene.boxes[i].center.x, scene.boxes[i].center.y, scene.boxes[i].center.z);
            glUniform3f(shader.getUniform((base + "halfSize").c_str()),
                scene.boxes[i].half.x, scene.boxes[i].half.y, scene.boxes[i].half.z);
            glUniform3f(shader.getUniform((base + "color").c_str()),
                scene.boxes[i].color.x, scene.boxes[i].color.y, scene.boxes[i].color.z);
            glUniform1i(shader.getUniform((base + "underwater").c_str()), scene.boxes[i].underwater ? 1 : 0);
        }

        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    std::cout << "[6] loop exited" << std::endl;
    glfwTerminate();
    return 0;
}