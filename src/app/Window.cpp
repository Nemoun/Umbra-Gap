#include "Window.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <array>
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

void Window::run(bool singleFrame) {
    std::printf("OpenGL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    while (!glfwWindowShouldClose(handle_)) {
        glfwPollEvents();
        if (glfwGetKey(handle_, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            break;
        }
        int width, height;
        glfwGetFramebufferSize(handle_, &width, &height);
        if (width == 0 || height == 0) {
            glfwWaitEventsTimeout(0.1);
            continue;
        }
        glViewport(0, 0, width, height);
        glClearColor(0.125f, 0.25f, 0.375f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (singleFrame) {
            std::array<unsigned char, 4> pixel{};
            glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
            if (pixel[0] < 30 || pixel[0] > 34 || pixel[1] < 62 || pixel[1] > 66 ||
                pixel[2] < 94 || pixel[2] > 98) {
                throw std::runtime_error("Framebuffer clear color verification failed");
            }
        }
        glfwSwapBuffers(handle_);
        if (singleFrame) {
            break;
        }
    }
}
}
