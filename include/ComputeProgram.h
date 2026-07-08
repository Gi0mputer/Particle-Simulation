#pragma once

#include <glad/glad.h>
#include <string>
#include <unordered_map>

// Incapsula un compute shader OpenGL: caricamento da file (con #define
// opzionali iniettati dopo #version), compile+link con errori dettagliati,
// e cache delle uniform location (glGetUniformLocation è una ricerca per
// stringa: farla una volta sola, non a ogni frame).
//
// Contratto dei setter: chiamare use() prima (glUniform* agisce sul program
// attivo). Uniform inesistenti (o eliminate dall'ottimizzatore) sono ignorate
// in silenzio, come il comportamento OpenGL standard con location -1.
class ComputeProgram
{
public:
    ComputeProgram() = default;
    ~ComputeProgram();

    ComputeProgram(const ComputeProgram&) = delete;
    ComputeProgram& operator=(const ComputeProgram&) = delete;

    // Ricarica sicura: distrugge l'eventuale program precedente
    void load(const std::string& filePath, const std::string& defines = "");
    void destroy();

    void use() const;
    GLuint id() const { return m_program; }

    void set1f(const char* name, float v);
    void set1i(const char* name, int v);
    void set1ui(const char* name, unsigned int v);
    void set2f(const char* name, float x, float y);
    void set2i(const char* name, int x, int y);
    void set3fv(const char* name, const float* v);

private:
    GLint uniformLocation(const char* name);

    GLuint m_program = 0;
    std::string m_filePath; // per messaggi d'errore
    std::unordered_map<std::string, GLint> m_locationCache;
};
