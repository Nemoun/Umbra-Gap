#include "../src/app/Input.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>
#include <initializer_list>

// Supply a focused keyboard snapshot without taking over the desktop.
struct GLFWwindow {
    int key = GLFW_KEY_UNKNOWN;
    int button = GLFW_RELEASE;
    double x = 0;
};

int glfwGetWindowAttrib(GLFWwindow*, int attribute) {
    return attribute == GLFW_FOCUSED ? GLFW_TRUE : GLFW_FALSE;
}

int glfwGetKey(GLFWwindow* window, int key) {
    return key == window->key ? GLFW_PRESS : GLFW_RELEASE;
}

void glfwGetWindowSize(GLFWwindow*, int* w, int* h) { *w = 960; *h = 540; }
int glfwGetMouseButton(GLFWwindow* window, int button) {
    return button == GLFW_MOUSE_BUTTON_LEFT ? window->button : GLFW_RELEASE;
}

void glfwSetInputMode(GLFWwindow*, int, int) {}

void glfwGetCursorPos(GLFWwindow* window, double* x, double* y) {
    *x = window->x;
    *y = 270;
}

int main() {
    GLFWwindow window;
    umbra::Input input(&window);
    window.key = GLFW_KEY_LEFT;
    if (input.sample().adjust != -1 || input.sample().adjust) return 1;
    window.key = GLFW_KEY_RIGHT;
    if (input.sample().adjust != 1 || input.sample().adjust) return 1;
    window.key = GLFW_KEY_DOWN;
    if (input.sample().menuStep != 1 || input.sample().menuStep) return 1;
    window.key = GLFW_KEY_UP;
    window.x = 480;
    window.button = GLFW_PRESS;
    const auto press = input.sample();
    if (press.menuStep != -1 || !press.pointerMoved || !press.click || !press.mouseDown ||
        press.pointerX != .5f || press.pointerY != .5f || input.sample().click) return 1;
    window.button = GLFW_RELEASE;
    if (input.sample().mouseDown) return 1;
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
