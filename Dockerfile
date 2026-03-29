FROM ubuntu:24.04 AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    git \
    ca-certificates && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . .

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMOODMUSIC_BUILD_TESTS=OFF && \
    cmake --build build --config Release -j"$(nproc)"

FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY --from=builder /app/build/mood_music_app /app/mood_music_app
COPY --from=builder /app/models /app/models
COPY --from=builder /app/data /app/data
COPY --from=builder /app/frontend /app/frontend

EXPOSE 8080
CMD ["./mood_music_app", "--server", "--host", "0.0.0.0", "--port", "8080"]

