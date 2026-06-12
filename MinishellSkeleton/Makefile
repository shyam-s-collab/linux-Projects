CC := gcc
CFLAGS := -Wall -Wextra -Werror -std=c99 -D_POSIX_C_SOURCE=200809L
TARGET := msh
SRCS := minishell.c

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(SRCS) main.h
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

test: $(TARGET)
	sh tests/run_tests.sh

clean:
	rm -f $(TARGET) *.o tests/output.txt tests/actual.txt
