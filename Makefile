CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -pthread -Iinclude
LDFLAGS = -pthread

SRCS    = src/main.c src/http.c src/server.c src/threadpool.c
OBJS    = $(SRCS:.c=.o)
TARGET  = chttp

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET) -p 8080 -d ./public -w 8

clean:
	rm -f $(OBJS) $(TARGET)
