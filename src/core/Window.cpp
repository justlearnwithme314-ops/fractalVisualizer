// Window.cpp - GLFW window management

#include "core/Window.h"
#include "core/GL.h"
#include <GLFW/glfw3.h>
#include <iostream>

namespace Fractal {

static void glfwErrorCallback(int code, const char* description) {
    std::cerr << "[GLFW] Error " << code << ": " << (description ? description : "") << std::endl;
}

Window::Window() = default;

Window::~Window() {
    destroy();
}

bool Window::create(const std::string& title, int width, int height) {
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::cerr << "[Window] Failed to initialize GLFW" << std::endl;
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    m_window = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);
    if (!m_window) {
        std::cerr << "[Window] Failed to create GLFW window (OpenGL 3.3 required)" << std::endl;
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(m_vsync ? 1 : 0);
    glfwSetWindowUserPointer(m_window, this);

    // Installed before ImGui, which chains to these
    glfwSetFramebufferSizeCallback(m_window, [](GLFWwindow* w, int fbw, int fbh) {
        auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
        if (self && self->m_resizeCallback) self->m_resizeCallback(fbw, fbh);
    });

    glfwSetKeyCallback(m_window, [](GLFWwindow* w, int key, int /*scancode*/, int action, int mods) {
        auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
        if (self && self->m_keyCallback) self->m_keyCallback(key, action, mods);
    });

    glfwSetDropCallback(m_window, [](GLFWwindow* w, int count, const char** paths) {
        auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
        if (self && self->m_dropCallback) {
            std::vector<std::string> pathList(paths, paths + count);
            self->m_dropCallback(pathList);
        }
    });

    m_title = title;
    m_width = width;
    m_height = height;
    m_windowedWidth = width;
    m_windowedHeight = height;

    std::cout << "[Window] Created " << width << "x" << height << std::endl;
    return true;
}

void Window::destroy() {
    if (m_window) {
        glfwDestroyWindow(m_window);
        m_window = nullptr;
        glfwTerminate();
    }
}

bool Window::shouldClose() const {
    return m_window ? glfwWindowShouldClose(m_window) != 0 : true;
}

void Window::setShouldClose(bool close) {
    if (m_window) glfwSetWindowShouldClose(m_window, close ? GLFW_TRUE : GLFW_FALSE);
}

void Window::pollEvents() {
    glfwPollEvents();
}

void Window::swapBuffers() {
    if (m_window) glfwSwapBuffers(m_window);
}

void Window::setTitle(const std::string& title) {
    m_title = title;
    if (m_window) glfwSetWindowTitle(m_window, title.c_str());
}

void Window::setFullscreen(bool fullscreen) {
    if (!m_window || fullscreen == m_fullscreen) return;

    if (fullscreen) {
        glfwGetWindowPos(m_window, &m_windowedX, &m_windowedY);
        glfwGetWindowSize(m_window, &m_windowedWidth, &m_windowedHeight);
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
        if (!mode) return;
        glfwSetWindowMonitor(m_window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    } else {
        glfwSetWindowMonitor(m_window, nullptr, m_windowedX, m_windowedY,
                             m_windowedWidth, m_windowedHeight, 0);
    }
    m_fullscreen = fullscreen;
    glfwSwapInterval(m_vsync ? 1 : 0);   // some drivers reset it on mode change
}

void Window::setVSync(bool enabled) {
    m_vsync = enabled;
    if (m_window) glfwSwapInterval(enabled ? 1 : 0);
}

void Window::getSize(int& width, int& height) const {
    if (m_window) {
        glfwGetFramebufferSize(m_window, &width, &height);
    } else {
        width = m_width;
        height = m_height;
    }
}

} // namespace Fractal
