#include "app/Application.hpp"
#include "scene/LevelLoader.hpp"

#include <cstdio>
#include <exception>
#include <string_view>

int main(int argc, char** argv) {
    if (argc == 4 && std::string_view(argv[1]) == "--validate-level") {
        try {
            umbra::loadLevel(argv[2], argv[3]);
            std::printf("Level %s is valid\n", argv[3]);
            return 0;
        } catch (const std::exception& error) {
            std::fprintf(stderr, "Umbra Gap: %s\n", error.what());
            return 1;
        }
    }
    auto mode = umbra::RunMode::Interactive;
    const bool museumV2 = argc == 2 && (std::string_view(argv[1]) == "--m27b-test" ||
                                        std::string_view(argv[1]) == "--m28-test" ||
                                        std::string_view(argv[1]) == "--m30-test" ||
                                        std::string_view(argv[1]) == "--m31a-test" ||
                                        std::string_view(argv[1]) == "--m31b-test" ||
                                        std::string_view(argv[1]) == "--m31c-test" ||
                                        std::string_view(argv[1]) == "--m31d-test" ||
                                        std::string_view(argv[1]) == "--m31e-test" ||
                                        std::string_view(argv[1]) == "--m32a-test" ||
                                        std::string_view(argv[1]) == "--m32b-test" ||
                                        std::string_view(argv[1]) == "--m32c-test" ||
                                        std::string_view(argv[1]) == "--m32d-test" ||
                                        std::string_view(argv[1]) == "--m32e-test");
    std::optional<umbra::GrayboxOptions> graybox;
    if (argc >= 2 && std::string_view(argv[1]) == "--graybox") {
        graybox.emplace();
        for (int i = 2; i < argc; ++i) {
            const std::string_view option = argv[i];
            if (option == "--spawn" && graybox->region.empty() && i + 1 < argc && argv[i + 1][0] != '-') {
                graybox->region = argv[++i];
            } else if (option == "--debug-unlock" && !graybox->unlock) {
                graybox->unlock = true;
            } else {
                std::fprintf(stderr, "Usage: umbra_checks --graybox [--spawn REGION] [--debug-unlock]\n");
                return 2;
            }
        }
    } else if (argc == 2 && std::string_view(argv[1]) == "--smoke-test") {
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
    } else if (argc == 2 && std::string_view(argv[1]) == "--m9-test") {
        mode = umbra::RunMode::Milestone9Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m10-test") {
        mode = umbra::RunMode::Milestone10Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m11-test") {
        mode = umbra::RunMode::Milestone11Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m12-test") {
        mode = umbra::RunMode::Milestone12Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m13-test") {
        mode = umbra::RunMode::Milestone13Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m14-test") {
        mode = umbra::RunMode::Milestone14Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m15-test") {
        mode = umbra::RunMode::Milestone15Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m16-test") {
        mode = umbra::RunMode::Milestone16Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m17-test") {
        mode = umbra::RunMode::Milestone17Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m18-test") {
        mode = umbra::RunMode::Milestone18Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m19-test") {
        mode = umbra::RunMode::Milestone19Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m20-test") {
        mode = umbra::RunMode::Milestone20Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m22-test") {
        mode = umbra::RunMode::Milestone22Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m23-test") {
        mode = umbra::RunMode::Milestone23Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m24-test") {
        mode = umbra::RunMode::Milestone24Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m27b-test") {
        mode = umbra::RunMode::Milestone27bTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m28-test") {
        mode = umbra::RunMode::Milestone28Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m30-test") {
        mode = umbra::RunMode::Milestone30Test;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m31a-test") {
        mode = umbra::RunMode::Milestone31aTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m31b-test") {
        mode = umbra::RunMode::Milestone31bTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m31c-test") {
        mode = umbra::RunMode::Milestone31cTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m31d-test") {
        mode = umbra::RunMode::Milestone31dTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m31e-test") {
        mode = umbra::RunMode::Milestone31eTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m32a-test") {
        mode = umbra::RunMode::Milestone32aTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m32b-test") {
        mode = umbra::RunMode::Milestone32bTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m32c-test") {
        mode = umbra::RunMode::Milestone32cTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m32d-test") {
        mode = umbra::RunMode::Milestone32dTest;
    } else if (argc == 2 && std::string_view(argv[1]) == "--m32e-test") {
        mode = umbra::RunMode::Milestone32eTest;
    } else {
        std::fprintf(stderr, "Usage: umbra_checks [--graybox [--spawn REGION] [--debug-unlock] | --smoke-test | --m2-test through --m20-test | --m22-test | --m23-test | --m24-test | --m27b-test | --m28-test | --m30-test | --m31a-test | --m31b-test | --m31c-test | --m31d-test | --m31e-test | --m32a-test | --m32b-test | --m32c-test | --m32d-test | --m32e-test | --validate-level FILE AREA]\n");
        return 2;
    }
    try {
        umbra::Application app(mode, std::move(graybox), museumV2);
        app.run();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Umbra Gap: %s\n", error.what());
        return 1;
    }
    return 0;
}
