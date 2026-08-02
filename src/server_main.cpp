#include "../include/httpserver.h"
#include <cstdlib>
#include <string>

int main(int argc, char** argv) {
    int port = 8080;

    // PaaS platforms (Render, Heroku, Railway, ...) assign a port at
    // deploy time and expect the app to bind to it via $PORT.
    if (const char* portEnv = std::getenv("PORT")) {
        int parsed = std::atoi(portEnv);
        if (parsed > 0) port = parsed;
    }

    if (argc > 1) {
        int parsed = std::atoi(argv[1]);
        if (parsed > 0) port = parsed;
    }

    Banking::HttpServer server(port, "web");
    server.run();
    return 0;
}
