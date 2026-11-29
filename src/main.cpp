#include "app/Window.hpp"

#include <cstdio>
#include <exception>
#include <string_view>

int main(int argc, char** argv) {
    const bool smokeTest = argc == 2 && std::string_view(argv[1]) == "--smoke-test";
    if (argc != 1 && !smokeTest) {
        std::fprintf(stderr, "Usage: umbra_gap [--smoke-test]\n");
        return 2;
    }
    try {
        umbra::Window window(smokeTest);
        window.run(smokeTest);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Umbra Gap: %s\n", error.what());
        return 1;
    }
    return 0;
}
