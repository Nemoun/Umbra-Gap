#pragma once

#include <filesystem>

namespace umbra {
class ShaderProgram {
public:
    ShaderProgram(const std::filesystem::path& vertexPath,
                  const std::filesystem::path& fragmentPath,
                  const std::filesystem::path& fragmentCommonPath = {},
                  const std::filesystem::path& vertexCommonPath = {});
    ~ShaderProgram();
    ShaderProgram(const ShaderProgram&) = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;

    void bind() const;
    int uniformLocation(const char* name) const;

private:
    unsigned int handle_ = 0;
};
}
