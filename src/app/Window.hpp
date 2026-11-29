#pragma once

struct GLFWwindow;

namespace umbra {
class Window {
public:
    explicit Window(bool hidden);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    GLFWwindow* handle() const { return handle_; }

private:
    GLFWwindow* handle_ = nullptr;
};
}
