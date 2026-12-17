#include "../src/app/Input.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>
#include <initializer_list>

// Supply a focused keyboard snapshot without taking over the desktop.
struct GLFWwindow {
    int key = GLFW_KEY_UNKNOWN;
};

int glfwGetWindowAttrib(GLFWwindow*, int attribute) {
    return attribute == GLFW_FOCUSED ? GLFW_TRUE : GLFW_FALSE;
}

int glfwGetKey(GLFWwindow* window, int key) {
    return key == window->key ? GLFW_PRESS : GLFW_RELEASE;
}

void glfwSetInputMode(GLFWwindow*, int, int) {}

void glfwGetCursorPos(GLFWwindow*, double* x, double* y) {
    *x = *y = 0;
}

int main() {
    GLFWwindow window;
    umbra::Input input(&window);
    for (int key : {GLFW_KEY_ENTER, GLFW_KEY_F3, GLFW_KEY_F4, GLFW_KEY_B,
                    GLFW_KEY_L, GLFW_KEY_F5, GLFW_KEY_R}) {
        window.key = key;
        const auto action = input.sample();
        if (action.switchLevel || action.moveCrate || action.toggleLight || action.holdPatrol ||
            action.confirm != (key == GLFW_KEY_ENTER) || action.toggleExposure != (key == GLFW_KEY_F3) ||
            action.resetScene != (key == GLFW_KEY_R)) {
            std::fprintf(stderr, "Unexpected release binding for GLFW key %d\n", key);
            return 1;
        }
    }
}
