#pragma once

// Librerie OpenGL e GLFW
#include <glad/glad.h>
#include <GLFW/glfw3.h>

class WindowManager {
public:
    WindowManager(const char* title);
    ~WindowManager();

    GLFWwindow* getWindow() const;
    bool shouldClose() const;
    void swapBuffers();

    // Dimensione corrente del framebuffer (finestra O fullscreen)
    int getWidth() const;
    int getHeight() const;

    void toggleFullscreen();
    bool getIsFullscreen() const { return isFullscreen; }
    void setFullscreen(bool enable);

private:
    static void framebufferSizeCallback(GLFWwindow* window, int width, int height);

    GLFWwindow* window;
    GLFWmonitor* monitor;

    // Dimensione corrente del framebuffer, aggiornata dal callback
    int currentWidth, currentHeight;
    // Posizione/dimensione della finestra in modalità windowed, salvate
    // prima di entrare in fullscreen e usate per il ripristino.
    // Tenerle separate da current*: prima erano lo stesso campo e il
    // callback le sovrascriveva con la dimensione fullscreen.
    int windowedX, windowedY, windowedWidth, windowedHeight;
    bool isFullscreen;
};
