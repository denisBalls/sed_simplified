CC = gcc
TARGET = sed_simplified 
SOURCES = main.c operations.c 
OBJECTS = main.o operations.o

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) -Wall -o $(TARGET) $(OBJECTS)

main.o: main.c operations.h
	$(CC) -Wall -c main.c

operations.o: operations.c operations.h
	$(CC) -Wall -c operations.c

test: $(TARGET)
	sh test.sh ./$(TARGET)

clean:
	rm -f $(OBJECTS) $(TARGET)


	
