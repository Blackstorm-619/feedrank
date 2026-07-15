FROM ubuntu:22.04

# Install all required packages
RUN apt-get update && apt-get install -y \
    cmake \
    g++ \
    sqlite3 \
    libsqlite3-dev \
    libboost-all-dev \
    nlohmann-json3-dev \
    && rm -rf /var/lib/apt/lists/*

# Copy Crow header (we'll include it in the source)
WORKDIR /app
COPY . .

# Create Crow header if not present
RUN mkdir -p /usr/local/include && \
    (test -f include/crow_all.h && cp include/crow_all.h /usr/local/include/) || true

# Build
RUN mkdir -p build && cd build && \
    cmake .. && \
    make -j$(nproc)

WORKDIR /data
EXPOSE 8080

CMD ["/app/build/feedrank"]
