;; "a tiny 16-bit executable that increments a register in a loop and outputs the value
;;   into the I/O port 0x10.

;;
;; Build it:
;;
;; as -32 guest.S -o guest.o
;;	ld -m elf_i386 --oformat binary -N -e _start -Ttext 0x10000 -o guest guest.o
.globl _start
.code16
_start:
  xorw %ax, %ax
loop:
	out %ax, $0x10
	inc %ax
	jmp loop
