// Window.h - GLFW window management

#pragma once

#include <string>
#include <vector>
#include <functional>

struct GLFWwindow;

namespace Fractal {

class Window {
public:
    Window();
    ~Window();

    // Creates the window and an OpenGL 3.3 core context (made current)
    bool create(const std::string& title, int width, int height);
    void destroy();

    void swapBuffers();
    void pollEvents();
    bool shouldClose() const;
    void setShouldClose(bool close);

    void setTitle(const std::string& title);
    void setVSync(bool enabled);
    bool isVSync() const { return m_vsync; }

    // Framebuffer size in pixels (differs from window size on HiDPI)
    void getSize(int& width, int& height) const;
    GLFWwindow* getHandle() const { return m_window; }

    void setFullscreen(bool fullscreen);
    bool isFullscreen() const { return m_fullscreen; }

    // Callbacks
    using ResizeCallback = std::function<void(int, int)>;
    using KeyCallback = std::function<void(int key, int action, int mods)>;
    using DropCallback = std::function<void(const std::vector<std::string>&)>;

    void setResizeCallback(ResizeCallback cb) { m_resizeCallback = std::move(cb); }
    void setKeyCallback(KeyCallback cb) { m_keyCallback = std::move(cb); }
    void setDropCallback(DropCallback cb) { m_dropCallback = std::move(cb); }

private:
    GLFWwindow* m_window = nullptr;
    std::string m_title;
    int m_width = 0;
    int m_height = 0;
    int m_windowedX = 100, m_windowedY = 100;
    int m_windowedWidth = 1280, m_windowedHeight = 720;
    bool m_fullscreen = false;
    bool m_vsync = true;

    ResizeCallback m_resizeCallback;
    KeyCallback m_keyCallback;
    DropCallback m_dropCallback;
};

} // namespace Fractal
