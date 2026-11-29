#include "Window.hpp"

#include "../render/Renderer.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace umbra {
namespace {
std::filesystem::path assetDirectory() {
    std::wstring executable(256, L'\0');
    while (true) {
        const auto size = static_cast<DWORD>(executable.size());
        const DWORD length = GetModuleFileNameW(nullptr, executable.data(), size);
        if (length == 0) {
            throw std::runtime_error("Cannot determine executable directory");
        }
        if (length < size) {
            executable.resize(length);
            return std::filesystem::path(executable).parent_path() / "assets";
        }
        executable.resize(executable.size() * 2);
    }
}
}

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
    const Renderer renderer(assetDirectory());
    const double startTime = glfwGetTime();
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
        renderer.draw(width, height, singleFrame ? 0.0 : glfwGetTime() - startTime);
        if (singleFrame) {
            renderer.verifyDepth(width, height);
        }
        glfwSwapBuffers(handle_);
        if (singleFrame) {
            break;
        }
    }
}
}
