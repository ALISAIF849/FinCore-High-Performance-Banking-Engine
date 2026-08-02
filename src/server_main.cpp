#include "../include/httpserver.h"
#include <cstdlib>
#include <string>

int main(int argc, char** argv) {
    int port = 8080;
    if (argc > 1) {
        port = std::atoi(argv[1]);
        if (port <= 0) port = 8080;
    }

    Banking::HttpServer server(port, "web");
    server.run();
    return 0;
}
