#include "ComputeProgram.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace
{
    std::string readFile(const std::string& filePath)
    {
        std::ifstream file(filePath);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open file: " + filePath);
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    // Inietta i #define subito dopo la riga #version (i define devono
    // seguire #version, che a sua volta deve essere la prima direttiva)
    std::string injectDefines(const std::string& source, const std::string& defines)
    {
        if (defines.empty()) return source;

        std::string result = source;
        size_t versionPos = result.find("#version");
        if (versionPos != std::string::npos) {
            size_t eol = result.find('\n', versionPos);
            if (eol != std::string::npos) {
                result.insert(eol + 1, defines + "\n");
                return result;
            }
        }
        return defines + "\n" + result;
    }
}

ComputeProgram::~ComputeProgram()
{
    destroy();
}

void ComputeProgram::destroy()
{
    if (m_program) {
        glDeleteProgram(m_program);
        m_program = 0;
    }
    m_locationCache.clear();
}

void ComputeProgram::load(const std::string& filePath, const std::string& defines)
{
    destroy();
    m_filePath = filePath;

    const std::string source = injectDefines(readFile(filePath), defines);

    GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[1024];
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
        glDeleteShader(shader);
        throw std::runtime_error("Compute shader compile error (" + filePath + "):\n" + infoLog);
    }

    m_program = glCreateProgram();
    glAttachShader(m_program, shader);
    glLinkProgram(m_program);
    glDeleteShader(shader);

    glGetProgramiv(m_program, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[1024];
        glGetProgramInfoLog(m_program, sizeof(infoLog), nullptr, infoLog);
        destroy();
        throw std::runtime_error("Compute shader link error (" + filePath + "):\n" + infoLog);
    }
}

void ComputeProgram::use() const
{
    glUseProgram(m_program);
}

GLint ComputeProgram::uniformLocation(const char* name)
{
    auto it = m_locationCache.find(name);
    if (it != m_locationCache.end()) {
        return it->second;
    }
    GLint location = glGetUniformLocation(m_program, name);
    m_locationCache.emplace(name, location);
    return location;
}

void ComputeProgram::set1f(const char* name, float v)              { glUniform1f(uniformLocation(name), v); }
void ComputeProgram::set1i(const char* name, int v)                { glUniform1i(uniformLocation(name), v); }
void ComputeProgram::set1ui(const char* name, unsigned int v)      { glUniform1ui(uniformLocation(name), v); }
void ComputeProgram::set2f(const char* name, float x, float y)     { glUniform2f(uniformLocation(name), x, y); }
void ComputeProgram::set2i(const char* name, int x, int y)         { glUniform2i(uniformLocation(name), x, y); }
void ComputeProgram::set3fv(const char* name, const float* v)      { glUniform3fv(uniformLocation(name), 1, v); }
