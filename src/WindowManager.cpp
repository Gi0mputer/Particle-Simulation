#include "WindowManager.h"
#include <iostream>
#include <stdexcept> // Per std::runtime_error

WindowManager::WindowManager(const char* title) : isFullscreen(false) {
    if (!glfwInit()) {
        throw std::runtime_error("Errore nell'inizializzazione di GLFW!");
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);

    // Dimensioni iniziali della finestra (metà dello schermo)
    windowedWidth = mode->width / 2;
    windowedHeight = mode->height / 2;
    windowedX = mode->width / 4;  // Posizione centrale
    windowedY = mode->height / 4;
    currentWidth = windowedWidth;
    currentHeight = windowedHeight;

    window = glfwCreateWindow(windowedWidth, windowedHeight, title, nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        throw std::runtime_error("Errore nella creazione della finestra!");
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

    // Salva la posizione attuale della finestra
    glfwGetWindowPos(window, &windowedX, &windowedY);

    // Associa l'oggetto WindowManager alla finestra
    glfwSetWindowUserPointer(window, this);
}

WindowManager::~WindowManager() {
    glfwDestroyWindow(window);
    glfwTerminate();
}

GLFWwindow* WindowManager::getWindow() const {
    return window;
}

bool WindowManager::shouldClose() const {
    return glfwWindowShouldClose(window);
}

void WindowManager::swapBuffers() {
    // Niente glfwPollEvents qui: gli eventi vengono già pollati una volta
    // per frame nel main loop (prima era chiamato due volte a frame)
    glfwSwapBuffers(window);
}

void WindowManager::framebufferSizeCallback(GLFWwindow* window, int width, int height) {

    glViewport(0, 0, width, height);

    WindowManager* wm = static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    wm->currentWidth = width;
    wm->currentHeight = height;
}

void WindowManager::toggleFullscreen() {
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);

    if (isFullscreen) {
        // Torna a finestra con posizione/dimensioni salvate
        glfwSetWindowMonitor(window, nullptr, windowedX, windowedY, windowedWidth, windowedHeight, 0);
    } else {
        // Salva dimensioni attuali della finestra (solo qui: il callback
        // aggiorna current*, non queste)
        glfwGetWindowPos(window, &windowedX, &windowedY);
        glfwGetWindowSize(window, &windowedWidth, &windowedHeight);

        // Passa a fullscreen
        glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    }

    isFullscreen = !isFullscreen;
}

void WindowManager::setFullscreen(bool enable) {
    if (isFullscreen != enable) {
        toggleFullscreen();
    }
}

int WindowManager::getWidth() const {
    return currentWidth;
}
int WindowManager::getHeight() const {
    return currentHeight;
}
