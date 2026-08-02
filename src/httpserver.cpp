#include "../include/httpserver.h"
#include "../include/logger.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>
#include <cstdint>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <process.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>
#include <cstring>
#endif

namespace Banking {

namespace {

// ---------------- Platform socket shim ----------------
// Only this block (plus thread spawning further down) differs between
// Windows (WinSock) and POSIX (BSD sockets/pthreads, used for e.g. a Linux
// container deployment). Everything else in this file — HTTP parsing,
// routing, static file serving — is plain portable C++.
#ifdef _WIN32
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;

bool platformInit() {
    WSADATA wsaData;
    return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
}
void platformCleanup() { WSACleanup(); }
void closeSocket(SocketHandle s) { closesocket(s); }

void setRecvTimeout(SocketHandle s, int seconds) {
    DWORD timeoutMs = static_cast<DWORD>(seconds) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
}

std::string currentThreadIdString() {
    return std::to_string(GetCurrentThreadId());
}
#else
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;

bool platformInit() { return true; }
void platformCleanup() {}
void closeSocket(SocketHandle s) { close(s); }

void setRecvTimeout(SocketHandle s, int seconds) {
    struct timeval tv;
    tv.tv_sec = seconds;
    tv.tv_usec = 0;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
}

std::string currentThreadIdString() {
    return std::to_string(reinterpret_cast<uintptr_t>(reinterpret_cast<void*>(pthread_self())));
}
#endif

std::string toLower(const std::string& value) {
    std::string result = value;
    std::transform(result.begin(), result.end(), result.begin(),
                  [](unsigned char c) { return std::tolower(c); });
    return result;
}

std::string trim(const std::string& value) {
    std::size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
    std::size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
    return value.substr(start, end - start);
}

// Extracts the value of "key" from a flat (non-nested) JSON object,
// handling both quoted-string and bare (numeric/bool) values.
std::string getJsonRaw(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    std::size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";

    pos += needle.size();
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (pos >= json.size() || json[pos] != ':') return "";
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;

    if (pos < json.size() && json[pos] == '"') {
        ++pos;
        std::string out;
        while (pos < json.size() && json[pos] != '"') {
            if (json[pos] == '\\' && pos + 1 < json.size()) {
                char next = json[pos + 1];
                if (next == 'n') out += '\n';
                else if (next == 't') out += '\t';
                else out += next;
                pos += 2;
            } else {
                out += json[pos];
                ++pos;
            }
        }
        return out;
    }

    std::size_t end = json.find_first_of(",}]", pos);
    if (end == std::string::npos) end = json.size();
    return trim(json.substr(pos, end - pos));
}

double getJsonNumber(const std::string& json, const std::string& key, double def = 0.0) {
    std::string raw = getJsonRaw(json, key);
    if (raw.empty()) return def;
    try {
        return std::stod(raw);
    } catch (...) {
        return def;
    }
}

std::string jsonError(const std::string& message) {
    return "{\"status\": \"error\", \"message\": \"" + message + "\"}";
}

std::string extensionOf(const std::string& path) {
    std::size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return "";
    return toLower(path.substr(dot + 1));
}

std::string contentTypeFor(const std::string& ext) {
    if (ext == "html") return "text/html; charset=utf-8";
    if (ext == "css") return "text/css; charset=utf-8";
    if (ext == "js") return "application/javascript; charset=utf-8";
    if (ext == "json") return "application/json; charset=utf-8";
    if (ext == "svg") return "image/svg+xml";
    if (ext == "png") return "image/png";
    if (ext == "ico") return "image/x-icon";
    return "application/octet-stream";
}

struct ParsedRequest {
    std::string method;
    std::string path;
    std::map<std::string, std::string> headers;
    std::string body;
    bool valid = false;
};

ParsedRequest parseRequest(SocketHandle client) {
    ParsedRequest req;
    std::string raw;
    char buffer[8192];

    std::size_t headerEnd = std::string::npos;
    while (headerEnd == std::string::npos) {
        int received = recv(client, buffer, sizeof(buffer), 0);
        if (received <= 0) return req;
        raw.append(buffer, received);
        headerEnd = raw.find("\r\n\r\n");
        if (raw.size() > 1 << 20) return req; // 1MB header guard
    }

    std::string headerBlock = raw.substr(0, headerEnd);
    std::string bodySoFar = raw.substr(headerEnd + 4);

    std::istringstream headerStream(headerBlock);
    std::string requestLine;
    std::getline(headerStream, requestLine);
    if (!requestLine.empty() && requestLine.back() == '\r') requestLine.pop_back();

    std::istringstream lineStream(requestLine);
    std::string version;
    lineStream >> req.method >> req.path >> version;
    if (req.method.empty() || req.path.empty()) return req;

    std::size_t queryPos = req.path.find('?');
    if (queryPos != std::string::npos) req.path = req.path.substr(0, queryPos);

    std::string headerLine;
    while (std::getline(headerStream, headerLine)) {
        if (!headerLine.empty() && headerLine.back() == '\r') headerLine.pop_back();
        if (headerLine.empty()) continue;
        std::size_t colon = headerLine.find(':');
        if (colon == std::string::npos) continue;
        std::string key = toLower(trim(headerLine.substr(0, colon)));
        std::string value = trim(headerLine.substr(colon + 1));
        req.headers[key] = value;
    }

    std::size_t contentLength = 0;
    auto it = req.headers.find("content-length");
    if (it != req.headers.end()) {
        try { contentLength = static_cast<std::size_t>(std::stoul(it->second)); } catch (...) {}
    }

    while (bodySoFar.size() < contentLength) {
        int received = recv(client, buffer, sizeof(buffer), 0);
        if (received <= 0) break;
        bodySoFar.append(buffer, received);
    }
    req.body = bodySoFar.substr(0, contentLength);

    req.valid = true;
    return req;
}

std::string bearerToken(const std::map<std::string, std::string>& headers) {
    auto it = headers.find("authorization");
    if (it == headers.end()) return "";
    const std::string& value = it->second;
    const std::string prefix = "Bearer ";
    if (value.rfind(prefix, 0) == 0) return value.substr(prefix.size());
    return value;
}

// Context handed to each worker thread; freed by the thread itself.
struct ClientJob {
    HttpServer* server;
    SocketHandle client;
};

void runClientJob(ClientJob* job) {
    job->server->handleClient(reinterpret_cast<void*>(static_cast<intptr_t>(job->client)));
    delete job;
}

#ifdef _WIN32
unsigned __stdcall clientThreadEntry(void* param) {
    runClientJob(static_cast<ClientJob*>(param));
    return 0;
}

bool spawnWorkerThread(ClientJob* job) {
    uintptr_t threadHandle = _beginthreadex(nullptr, 0, clientThreadEntry, job, 0, nullptr);
    if (threadHandle == 0) return false;
    CloseHandle(reinterpret_cast<HANDLE>(threadHandle));
    return true;
}
#else
void* clientThreadEntry(void* param) {
    runClientJob(static_cast<ClientJob*>(param));
    return nullptr;
}

bool spawnWorkerThread(ClientJob* job) {
    pthread_t thread;
    if (pthread_create(&thread, nullptr, clientThreadEntry, job) != 0) return false;
    pthread_detach(thread);
    return true;
}
#endif

} // namespace

HttpServer::HttpServer(int portNum, const std::string& root) : webRoot(root), port(portNum) {}

std::string HttpServer::serveStaticFile(const std::string& path, std::string& outContentType, int& outStatus) {
    if (path.find("..") != std::string::npos) {
        outStatus = 403;
        outContentType = "text/plain";
        return "Forbidden";
    }

    std::string relative = (path == "/" || path.empty()) ? "/index.html" : path;
    std::string fullPath = webRoot + relative;

    std::ifstream file(fullPath, std::ios::binary);
    if (!file.is_open()) {
        outStatus = 404;
        outContentType = "text/plain";
        return "Not Found";
    }

    std::ostringstream contents;
    contents << file.rdbuf();
    outStatus = 200;
    outContentType = contentTypeFor(extensionOf(fullPath));
    return contents.str();
}

std::string HttpServer::handleRequest(const std::string& method, const std::string& path,
                                     const std::string& body, const std::string& authToken,
                                     std::string& outContentType, int& outStatus) {
    outContentType = "application/json; charset=utf-8";
    outStatus = 200;

    if (method == "GET" && path == "/api/health") {
        return "{\"status\": \"success\", \"message\": \"FINCORE API is online\"}";
    }

    if (method == "POST" && path == "/api/account/create") {
        return bankingServer.createAccount(
            getJsonRaw(body, "userName"), getJsonRaw(body, "email"),
            getJsonRaw(body, "phone"), getJsonRaw(body, "password"),
            getJsonRaw(body, "accountType").empty() ? "savings" : getJsonRaw(body, "accountType"));
    }

    if (method == "POST" && path == "/api/account/login") {
        return bankingServer.login(getJsonRaw(body, "userName"), getJsonRaw(body, "password"));
    }

    if (method == "POST" && path == "/api/account/logout") {
        bool ok = bankingServer.logout(authToken);
        return ok ? "{\"status\": \"success\", \"message\": \"Logged out\"}"
                 : jsonError("No active session");
    }

    if (method == "GET" && path == "/api/account/balance") {
        return bankingServer.getBalance(authToken);
    }

    if (method == "GET" && path == "/api/account/info") {
        return bankingServer.getAccountInfo(authToken);
    }

    if (method == "POST" && path == "/api/transaction/deposit") {
        return bankingServer.deposit(authToken, getJsonNumber(body, "amount"), getJsonRaw(body, "description"));
    }

    if (method == "POST" && path == "/api/transaction/withdraw") {
        return bankingServer.withdraw(authToken, getJsonNumber(body, "amount"), getJsonRaw(body, "description"));
    }

    if (method == "POST" && path == "/api/transaction/transfer") {
        return bankingServer.transfer(authToken, getJsonRaw(body, "toAccountID"),
                                     getJsonNumber(body, "amount"), getJsonRaw(body, "description"));
    }

    if (method == "GET" && path == "/api/transaction/history") {
        return bankingServer.getTransactionHistory(authToken);
    }

    if (method == "GET" && path == "/api/fraud/alerts") {
        return bankingServer.getFraudAlerts(authToken);
    }

    if (method == "GET" && path == "/api/admin/accounts") {
        return bankingServer.getAllAccounts(authToken);
    }

    if (method == "GET" && path == "/api/admin/transactions") {
        return bankingServer.getAllTransactions(authToken);
    }

    if (method == "GET" && path == "/api/admin/stats") {
        return bankingServer.getSystemStats(authToken);
    }

    if (method == "GET") {
        return serveStaticFile(path, outContentType, outStatus);
    }

    outStatus = 404;
    return jsonError("Unknown endpoint");
}

void HttpServer::run() {
    if (!platformInit()) {
        std::cerr << "Socket subsystem init failed\n";
        return;
    }

    SocketHandle listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == kInvalidSocket) {
        std::cerr << "Failed to create socket\n";
        platformCleanup();
        return;
    }

    int reuse = 1;
    setsockopt(listenSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(listenSocket, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) < 0) {
        std::cerr << "Bind failed on port " << port << "\n";
        closeSocket(listenSocket);
        platformCleanup();
        return;
    }

    if (listen(listenSocket, SOMAXCONN) < 0) {
        std::cerr << "Listen failed\n";
        closeSocket(listenSocket);
        platformCleanup();
        return;
    }

    std::cout << "FINCORE HTTP server listening on http://0.0.0.0:" << port << "\n";
    std::cout << "Serving frontend from: " << webRoot << "\n";
    Logger::getInstance()->info("HTTP server started on port " + std::to_string(port));

    while (true) {
        sockaddr_in clientAddr{};
#ifdef _WIN32
        int clientAddrLen = sizeof(clientAddr);
#else
        socklen_t clientAddrLen = sizeof(clientAddr);
#endif
        SocketHandle client = accept(listenSocket, reinterpret_cast<sockaddr*>(&clientAddr), &clientAddrLen);
        if (client == kInvalidSocket) continue;

        // Guard against a client that connects but never sends a full request
        // (e.g. a port probe) — without this, one stalled connection would
        // hang the worker thread handling it forever.
        setRecvTimeout(client, 5);

        // Hand the connection off to its own worker thread so slow or
        // concurrent clients don't block each other; run() immediately loops
        // back to accept() the next connection.
        ClientJob* job = new ClientJob{this, client};
        if (!spawnWorkerThread(job)) {
            Logger::getInstance()->error("Failed to spawn worker thread for a client connection");
            delete job;
            closeSocket(client);
            continue;
        }
    }

    closeSocket(listenSocket);
    platformCleanup();
}

void HttpServer::handleClient(void* clientSocketPtr) {
    SocketHandle client = static_cast<SocketHandle>(reinterpret_cast<intptr_t>(clientSocketPtr));

    ParsedRequest req = parseRequest(client);
    if (!req.valid) {
        closeSocket(client);
        return;
    }

    std::string responseBody;
    std::string contentType;
    int status = 200;

    if (req.method == "OPTIONS") {
        status = 204;
        contentType = "text/plain";
    } else {
        Logger::getInstance()->info("[thread " + currentThreadIdString() + "] " +
                                   req.method + " " + req.path);
        LockGuard lock(requestMutex);
        responseBody = handleRequest(req.method, req.path, req.body, bearerToken(req.headers),
                                    contentType, status);
    }

    std::string statusText = status == 200 ? "OK"
                            : status == 204 ? "No Content"
                            : status == 403 ? "Forbidden"
                            : status == 404 ? "Not Found"
                            : "Error";

    std::ostringstream response;
    response << "HTTP/1.1 " << status << " " << statusText << "\r\n"
             << "Content-Type: " << contentType << "\r\n"
             << "Content-Length: " << responseBody.size() << "\r\n"
             << "Access-Control-Allow-Origin: *\r\n"
             << "Access-Control-Allow-Headers: Content-Type, Authorization\r\n"
             << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
             << "Connection: close\r\n\r\n"
             << responseBody;

    std::string responseStr = response.str();
    send(client, responseStr.c_str(), static_cast<int>(responseStr.size()), 0);
    closeSocket(client);
}

} // namespace Banking
