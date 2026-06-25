CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O2 -DRESERVA_HTTP
TARGET = reserva_aerea
SRC = reserva_aerea.c

.PHONY: all build run server clean docker-build docker-run

all: build

build:
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

run: build
	./$(TARGET)

server: build
	./$(TARGET) --http

clean:
	rm -f $(TARGET)

docker-build:
	docker build -t reserva-aerea .

docker-run: docker-build
	docker run --rm -p 8080:8080 -e PORT=8080 reserva-aerea
