#include "shader.hpp"
#include "shader_source.hpp"

#include <cstdint>

#include <Eigen/Core>
#ifdef _WIN32
    #include <Windows.h>
#endif
#include <glad/glad.h>

using Eigen::Matrix4f;
using Eigen::Vector3f;
using std::make_unique;
using std::shared_ptr;
using std::unique_ptr;

Shader::Shader(const shared_ptr<spdlog::logger>& logger) : logger(logger)
{
}

Shader::~Shader()
{
    glDeleteProgram(this->id);
}

bool Shader::load_vertex_shader(const char* file_path)
{
    if (!shader_source::read(file_path, vertex_shader_source)) {
        logger->error("Unable to read vertex shader (missing, empty or invalid): {}", file_path);
        return false;
    }
    logger->info("The loaded vertex shader: {}", file_path);
    return true;
}

bool Shader::load_fragment_shader(const char* file_path)
{
    if (!shader_source::read(file_path, fragment_shader_source)) {
        logger->error("Unable to read fragment shader (missing, empty or invalid): {}", file_path);
        return false;
    }
    logger->info("The loaded fragment shader: {}", file_path);
    return true;
}

bool Shader::compile()
{
    if (vertex_shader_source.empty() || fragment_shader_source.empty()) {
        logger->error("Cannot compile: vertex or fragment shader source was not loaded.");
        return false;
    }

    static constexpr unsigned int no_shader     = static_cast<unsigned int>(-1);
    unsigned int                  vertex_shader = no_shader, fragment_shader = no_shader;
    int                           success;
    unique_ptr<char[]>            compile_info = make_unique<char[]>(512);
    const char*                   shader_code  = vertex_shader_source.c_str();

    vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    shader_code   = vertex_shader_source.c_str();
    glShaderSource(vertex_shader, 1, &shader_code, nullptr);
    glCompileShader(vertex_shader);
    glGetShaderiv(vertex_shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(vertex_shader, 512, nullptr, compile_info.get());
        logger->warn("Vertex shader {} compilation failed: {}", vertex_shader, compile_info.get());
        goto end_of_compilation;
    }
    logger->debug("Vertex shader {} compiled successfully.", vertex_shader);

    fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    shader_code     = fragment_shader_source.c_str();
    glShaderSource(fragment_shader, 1, &shader_code, nullptr);
    glCompileShader(fragment_shader);
    glGetShaderiv(fragment_shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(fragment_shader, 512, nullptr, compile_info.get());
        logger->warn(
            "Fragment shader {} compilation failed: {}", fragment_shader, compile_info.get()
        );
        goto end_of_compilation;
    }
    logger->debug("Fragment shader {} compiled successfully.", fragment_shader);

    id = glCreateProgram();
    glAttachShader(this->id, vertex_shader);
    glAttachShader(this->id, fragment_shader);
    glLinkProgram(this->id);
    glGetProgramiv(this->id, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(this->id, 512, nullptr, compile_info.get());
        logger->warn("Shader Program {} link failed: {}", this->id, compile_info.get());
        glDeleteProgram(this->id);
        id = 0;
        goto end_of_compilation;
    }
    logger->info("Shader program {} link succeeded", this->id);

end_of_compilation:
    if (vertex_shader != no_shader)
        glDeleteShader(vertex_shader);
    if (fragment_shader != no_shader)
        glDeleteShader(fragment_shader);

    return static_cast<bool>(success);
}

void Shader::use() const
{
    glUseProgram(this->id);
}

template<>
bool Shader::set_uniform(const char* name, const bool& value) const
{
    int location = glGetUniformLocation(this->id, name);
    if (location == -1)
        return false;
    glUniform1i(location, value ? GL_TRUE : GL_FALSE);
    return true;
}

template<>
bool Shader::set_uniform(const char* name, const float& value) const
{
    int location = glGetUniformLocation(this->id, name);
    if (location == -1)
        return false;
    glUniform1f(location, value);
    return true;
}

template<>
bool Shader::set_uniform(const char* name, const Vector3f& value) const
{
    int location = glGetUniformLocation(this->id, name);
    if (location == -1)
        return false;
    glUniform3f(location, value.x(), value.y(), value.z());
    return true;
}

template<>
bool Shader::set_uniform(const char* name, const Matrix4f& value) const
{
    int location = glGetUniformLocation(this->id, name);
    if (location == -1)
        return false;
    glUniformMatrix4fv(location, 1, GL_FALSE, value.data());
    return true;
}
