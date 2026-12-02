# Multi-stage build for Oracle Cloud (works on both ARM64 Ampere A1 and x86_64)
FROM rust:1.85-slim-bookworm AS builder

WORKDIR /app
COPY Cargo.toml ./
# Cache dependencies
RUN mkdir src && echo "fn main() {}" > src/main.rs && cargo build --release && rm -rf src

COPY src ./src
RUN touch src/main.rs && cargo build --release

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates && rm -rf /var/lib/apt/lists/*
RUN useradd --system --uid 10001 --create-home --shell /usr/sbin/nologin werk

WORKDIR /app
COPY --from=builder /app/target/release/werk-yggdrasil /usr/local/bin/werk-yggdrasil
RUN mkdir -p /data && chown -R werk:werk /data

USER werk
ENV BIND_ADDR=0.0.0.0:8080
ENV DATA_DIR=/data
EXPOSE 8080

ENTRYPOINT ["/usr/local/bin/werk-yggdrasil"]
