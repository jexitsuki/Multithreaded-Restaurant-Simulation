CC = gcc
CFLAGS = -Wall -pthread
TARGET = restaurant
SOURCES = main.c restaurant.c queue.c logging.c threads.c
OBJECTS = $(SOURCES:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJECTS)

%.o: %.c restaurant.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(OBJECTS) restaurant.log

.PHONY: all clean

