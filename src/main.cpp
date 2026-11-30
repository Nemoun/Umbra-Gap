#include "app/Application.hpp"

#include <cstdio>
#include <exception>
#include <string_view>

int main(int argc, char** argv) {
    auto mode = umbra::RunMode::Interactive;
    if (argc == 2 && std::string_view(argv[1]) == "--smoke-test") {
        mode = umbra::RunMode::SmokeTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m2-test") {
        mode = umbra::RunMode::Milestone2Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m3-test") {
        mode = umbra::RunMode::Milestone3Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m4-test") {
        mode = umbra::RunMode::Milestone4Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m5-test") {
        mode = umbra::RunMode::Milestone5Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m6-test") {
        mode = umbra::RunMode::Milestone6Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m7-test") {
        mode = umbra::RunMode::Milestone7Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m8-test") {
        mode = umbra::RunMode::Milestone8Test;
    } else if (argc != 1) {
        std::fprintf(stderr, "Usage: umbra_gap [--smoke-test | --m2-test | --m3-test | --m4-test | --m5-test | --m6-test | --m7-test | --m8-test]\n");
        return 2;
    }
    try {
        umbra::Application app(mode);
        app.run();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Umbra Gap: %s\n", error.what());
        return 1;
    }
    return 0;
}
