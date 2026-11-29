#include "Window.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <cstdio>
#include <stdexcept>

namespace umbra {
Window::Window(bool hidden) {
    glfwSetErrorCallback([](int code, const char* message) {
        std::fprintf(stderr, "GLFW %d: %s\n", code, message);
    });
    if (!glfwInit()) {
        throw std::runtime_error("GLFW initialization failed");
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, hidden ? GLFW_FALSE : GLFW_TRUE);
    handle_ = glfwCreateWindow(960, 540, "Umbra Gap", nullptr, nullptr);
    if (!handle_) {
        glfwTerminate();
        throw std::runtime_error("OpenGL 3.3 Core window creation failed");
    }
    glfwMakeContextCurrent(handle_);
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK || !GLEW_VERSION_3_3) {
        glfwDestroyWindow(handle_);
        glfwTerminate();
        throw std::runtime_error("OpenGL 3.3 function loading failed");
    }
    glfwSwapInterval(hidden ? 0 : 1);
}

Window::~Window() {
    glfwDestroyWindow(handle_);
    glfwTerminate();
}

}
