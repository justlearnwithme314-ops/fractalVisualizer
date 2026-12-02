// main.cpp - Application entry point

#include "core/Application.h"
#include <iostream>

int main(int argc, char* argv[]) {
    std::cout << "Fractal - Version " FRACTAL_VERSION_STRING << std::endl;
    std::cout << "License: see EULA.txt" << std::endl;
    std::cout << std::endl;

    Fractal::Application& app = Fractal::Application::getInstance();

    // Projects passed on the command line (*.fractal) are loaded during initialize()
    if (!app.initialize(argc, argv)) {
        app.shutdown();
        return 1;
    }

    app.run();
    const int code = app.exitCode();
    app.shutdown();
    return code;
}
