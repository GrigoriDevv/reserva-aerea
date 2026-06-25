FROM gcc:14-bookworm AS builder

WORKDIR /app
COPY reserva_aerea.c .
RUN gcc -Wall -Wextra -std=c99 -O2 -DRESERVA_HTTP -o reserva_aerea reserva_aerea.c

FROM debian:bookworm-slim

WORKDIR /app

RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates \
    && rm -rf /var/lib/apt/lists/*

COPY --from=builder /app/reserva_aerea .
COPY frontend ./frontend

ENV PORT=8080
EXPOSE 8080

CMD ["./reserva_aerea", "--http"]
