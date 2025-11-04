CC = clang
CFLAGS = -Wall -Wextra -Iinclude -Isrc/parser -pthread

SRC = src/main.c \
      src/parser/parser.c \
      src/sim/simulation.c

BIN = build/doom_sim

all: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $(BIN) $(SRC)

clean:
	rm -f $(BIN)
