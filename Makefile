
CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2
TARGET = reader_writer

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) main.c -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all run clean
