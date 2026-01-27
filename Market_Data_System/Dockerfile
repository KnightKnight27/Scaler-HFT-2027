# Build stage
FROM ubuntu:22.04 AS builder

# Avoid timezone prompts
ENV DEBIAN_FRONTEND=noninteractive

# Install build dependencies
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    libboost-system-dev \
    libfmt-dev \
    nlohmann-json3-dev \
    && rm -rf /var/lib/apt/lists/*

# Copy source code
WORKDIR /app
COPY CMakeLists.txt .
COPY include/ include/
COPY src/ src/

# Build
RUN mkdir build && cd build && \
    cmake .. && \
    cmake --build . -j$(nproc)

# Runtime stage
FROM ubuntu:22.04 AS runtime

# Install runtime dependencies
RUN apt-get update && apt-get install -y \
    libboost-system1.74.0 \
    libfmt8 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Copy executables from builder
COPY --from=builder /app/build/publisher /app/
COPY --from=builder /app/build/shm_consumer /app/
COPY --from=builder /app/build/tcp_consumer /app/

# Default command
CMD ["./publisher"]
