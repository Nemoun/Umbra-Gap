#include "ShaderProgram.hpp"

#include <GL/glew.h>

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace umbra {
namespace {
struct Shader {
    GLuint handle;
    ~Shader() { glDeleteShader(handle); }
};

std::string readSource(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open shader: " + path.u8string());
    }
    std::ostringstream source;
    source << file.rdbuf();
    if (!source) {
        throw std::runtime_error("Cannot read shader: " + path.u8string());
    }
    return source.str();
}

void compile(GLuint shader, const std::filesystem::path& path,
             const std::filesystem::path& commonPath = {}) {
    std::string source = readSource(path);
    std::string sourceLabel = path.u8string();
    if (!commonPath.empty()) {
        const auto versionEnd = source.find('\n');
        if (source.compare(0, 8, "#version") != 0 || versionEnd == std::string::npos) {
            throw std::runtime_error("Expected #version before shared GLSL: " + sourceLabel);
        }
        source.insert(versionEnd + 1, "#line 1 1\n" + readSource(commonPath) + "\n#line 2 0\n");
        sourceLabel += " (source 1: " + commonPath.u8string() + ")";
    }
    const char* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);

    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::string log(length > 0 ? length : 1, '\0');
        GLsizei written = 0;
        glGetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), &written, log.data());
        log.resize(written);
        throw std::runtime_error("Shader compilation failed: " + sourceLabel + "\n" + log);
    }
}
}

ShaderProgram::ShaderProgram(const std::filesystem::path& vertexPath,
                             const std::filesystem::path& fragmentPath,
                             const std::filesystem::path& fragmentCommonPath,
                             const std::filesystem::path& vertexCommonPath) {
    const Shader vertex{glCreateShader(GL_VERTEX_SHADER)};
    const Shader fragment{glCreateShader(GL_FRAGMENT_SHADER)};
    compile(vertex.handle, vertexPath, vertexCommonPath);
    compile(fragment.handle, fragmentPath, fragmentCommonPath);

    handle_ = glCreateProgram();
    glAttachShader(handle_, vertex.handle);
    glAttachShader(handle_, fragment.handle);
    glLinkProgram(handle_);

    GLint linked = GL_FALSE;
    glGetProgramiv(handle_, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        GLint length = 0;
        glGetProgramiv(handle_, GL_INFO_LOG_LENGTH, &length);
        std::string log(length > 0 ? length : 1, '\0');
        GLsizei written = 0;
        glGetProgramInfoLog(handle_, static_cast<GLsizei>(log.size()), &written, log.data());
        glDeleteProgram(handle_);
        log.resize(written);
        throw std::runtime_error("Shader link failed: " + vertexPath.u8string() +
                                 " and " + fragmentPath.u8string() + "\n" + log);
    }
    glDetachShader(handle_, vertex.handle);
    glDetachShader(handle_, fragment.handle);
}

ShaderProgram::~ShaderProgram() {
    glDeleteProgram(handle_);
}

void ShaderProgram::bind() const {
    glUseProgram(handle_);
}

int ShaderProgram::uniformLocation(const char* name) const {
    const GLint location = glGetUniformLocation(handle_, name);
    if (location < 0) {
        throw std::runtime_error(std::string("Missing shader uniform: ") + name);
    }
    return location;
}
}
