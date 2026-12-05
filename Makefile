CC = gcc
AS = nasm
LD = ld

CFLAGS = -m32 -ffreestanding -O2 -Wall -Wextra -fno-exceptions -fno-stack-protector -I.
ASFLAGS = -f elf32
LDFLAGS = -m elf_i386 -T linker.ld

SRCS_C = $(wildcard kernel/*.c drivers/*.c cpu/*.c mm/*.c proc/*.c fs/*.c shell/*.c)
SRCS_S = $(wildcard boot/*.s cpu/*.s proc/*.s)
OBJS = $(SRCS_C:.c=.o) $(SRCS_S:.s=.o)

all: minios.iso

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.s
	$(AS) $(ASFLAGS) $< -o $@

kernel.bin: $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $^

minios.iso: kernel.bin
	cp kernel.bin iso/boot/kernel.bin
	grub-mkrescue -o minios.iso iso

run: minios.iso
	qemu-system-i386 -cdrom minios.iso

clean:
	rm -f $(OBJS) kernel.bin minios.iso iso/boot/kernel.bin
