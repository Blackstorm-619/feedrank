# syntax=docker/dockerfile:1

# ---------- Build stage: compile and run unit tests ----------
FROM debian:bookworm-slim AS build

RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates \
        cmake \
        g++ \
        make \
        libsqlite3-dev \
        libboost-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY CMakeLists.txt ./
COPY include ./include
COPY src ./src
COPY tests ./tests

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j"$(nproc)" \
    && ctest --test-dir build --output-on-failure

# ---------- Runtime stage: binary + minimal runtime libs ----------
FROM debian:bookworm-slim AS runtime

RUN apt-get update && apt-get install -y --no-install-recommends \
        libsqlite3-0 \
        curl \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --system --uid 10001 --no-create-home feedrank \
    && mkdir -p /data && chown feedrank:feedrank /data

COPY --from=build /src/build/feedrank /usr/local/bin/feedrank

ENV PORT=8080 \
    DB_PATH=/data/feedrank.db \
    FEEDRANK_DEV=0

USER feedrank
WORKDIR /data
EXPOSE 8080

HEALTHCHECK --interval=30s --timeout=5s --start-period=5s --retries=3 \
    CMD curl -fsS "http://localhost:${PORT}/health" || exit 1

CMD ["feedrank"]
