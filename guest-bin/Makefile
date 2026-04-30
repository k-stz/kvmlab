##
# Project Title
#
# @file
# @version 0.1

# "It was deliberate that we compiled it as an archaic 16-bit app, because the KVM VCPU
# starts can run in multiple modes, much like the real x86 processor. The simplest mode is
# “real” mode, which has been used to run 16-bit code from the last century."

CC = as
CFLAGS = -32

TARGET = guest.o
SRC = guest.as

all: run

run: $(TARGET)
    # as -32 vm-kernel.as -o guest.o
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) #  && ./$(TARGET)
	ld -m elf_i386 --oformat binary -N -e _start -Ttext 0x10000 -o guest guest.o

clean:
	rm -f $(TARGET)
# end##
