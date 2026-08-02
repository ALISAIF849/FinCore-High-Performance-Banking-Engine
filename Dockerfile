# Builds and runs the FINCORE HTTP API server + web dashboard on Linux.
# The CLI app (src/main.cpp) isn't part of this image — only the server.

# ---- Build stage ----
FROM gcc:13-bookworm AS build
WORKDIR /app

COPY include/ include/
COPY src/ src/

RUN g++ -std=c++17 -O2 -Wall -Wextra -I./include \
    src/server_main.cpp src/httpserver.cpp src/account.cpp \
    src/transaction.cpp src/frauddetection.cpp src/server.cpp \
    -pthread -static-libgcc -static-libstdc++ -o fincore_server

# ---- Runtime stage ----
FROM debian:bookworm-slim
WORKDIR /app

COPY --from=build /app/fincore_server ./fincore_server
COPY web/ web/

RUN mkdir -p database logs

# Render (and most PaaS platforms) inject $PORT at runtime; server_main.cpp
# reads it and falls back to 8080 if unset.
EXPOSE 8080
CMD ["./fincore_server"]
