#include "Shader.h"
#include <fstream>
#include <sstream>
#include <iostream>

static std::string readFile(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        std::cerr << "Cannot open file: " << path << std::endl;
        return "";
    }
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static GLuint compileShader(GLenum type, const std::string& src) {
    GLuint s = glCreateShader(type);
    const char* c = src.c_str();
    glShaderSource(s, 1, &c, nullptr);
    glCompileShader(s);

    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, 2048, nullptr, log);
        std::cerr << "Shader compile error (" << (type == GL_VERTEX_SHADER ? "VS" : "FS") << "):\n" << log << std::endl;
    }
    return s;
}

Shader::Shader() : program(0) {}

Shader::~Shader() {
    if (program) {
        glDeleteProgram(program);
        program = 0;
    }
}

bool Shader::load(const std::string& vsPath, const std::string& fsPath) {
    std::string vsSrc = readFile(vsPath);
    std::string fsSrc = readFile(fsPath);
    if (vsSrc.empty() || fsSrc.empty()) {
        std::cerr << "Shader source files are empty or missing." << std::endl;
        return false;
    }
    return loadFromSource(vsSrc, fsSrc);
}

bool Shader::loadFromSource(const std::string& vsSrc, const std::string& fsSrc) {
    if (vsSrc.empty() || fsSrc.empty()) {
        std::cerr << "Shader source is empty." << std::endl;
        return false;
    }

    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);

    GLint vsOk = 0, fsOk = 0;
    glGetShaderiv(vs, GL_COMPILE_STATUS, &vsOk);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &fsOk);

    if (!vsOk || !fsOk) {
        glDeleteShader(vs);
        glDeleteShader(fs);
        std::cerr << "One or both shaders failed to compile." << std::endl;
        return false;
    }

    program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(program, 2048, nullptr, log);
        std::cerr << "Program link error:\n" << log << std::endl;
        glDeleteProgram(program);
        program = 0;
        glDeleteShader(vs);
        glDeleteShader(fs);
        return false;
    }

    glDetachShader(program, vs);
    glDetachShader(program, fs);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return true;
}

void Shader::use() const {
    glUseProgram(program);
}

GLuint Shader::getUniform(const char* name) const {
    return glGetUniformLocation(program, name);
}