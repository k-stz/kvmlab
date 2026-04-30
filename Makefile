##
# Project Title
#
# @file
# @version 0.1
CC = gcc
CFLAGS = -Wall -Wextra -O2

TARGET = kvm_test
SRC = kvm_test.c

all: run

run: $(TARGET)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) && ./$(TARGET)

clean:
	rm -f $(TARGET)
# end##
