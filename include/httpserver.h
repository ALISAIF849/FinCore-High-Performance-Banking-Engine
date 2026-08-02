#ifndef HTTPSERVER_H
#define HTTPSERVER_H

#include <string>
#include "server.h"
#include "lock.h"

namespace Banking {

// HTTP/1.1 server (raw BSD/WinSock sockets — implementation picks the right
// one per platform) that exposes BankingServer over JSON endpoints and
// serves the static web/ frontend. Each accepted connection is handled on
// its own worker thread (see run()); requestMutex serializes access to the
// shared BankingServer instance, which has no internal locking of its own.
class HttpServer {
private:
    BankingServer bankingServer;
    std::string webRoot;
    int port;
    Mutex requestMutex;

    std::string handleRequest(const std::string& method, const std::string& path,
                             const std::string& body,
                             const std::string& authToken,
                             std::string& outContentType, int& outStatus);

    std::string serveStaticFile(const std::string& path, std::string& outContentType, int& outStatus);

public:
    explicit HttpServer(int port = 8080, const std::string& webRoot = "web");

    // Handles one already-accepted connection end-to-end (parse, route,
    // respond, close). Takes the platform socket handle smuggled through
    // void* so this header doesn't need to pull in <winsock2.h>/<sys/socket.h>.
    // Public so the worker-thread trampoline in httpserver.cpp can call it.
    void handleClient(void* clientSocket);

    // Blocks forever: accepts connections and spawns a worker thread per
    // connection so multiple requests are served concurrently.
    void run();
};

} // namespace Banking

#endif // HTTPSERVER_H
