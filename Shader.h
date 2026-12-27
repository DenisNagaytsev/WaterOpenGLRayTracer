#pragma once
#include <string>
#include <GL/glew.h>

class Shader {
public:
    GLuint program;
    Shader();
    ~Shader();

    bool load(const std::string& vsPath, const std::string& fsPath);
    bool loadFromSource(const std::string& vsSrc, const std::string& fsSrc);

    void use() const;
    GLuint getUniform(const char* name) const;
};