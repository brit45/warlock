# Automatically generate lists of sources using wildcard.
C_SOURCES = $(wildcard kernel/*.c kernel/lib/*.c kernel/lib/gnu/*.c drivers/*.c)
HEADERS   = $(wildcard kernel/*.h kernel/lib/*.h kernel/lib/gnu/*.h drivers/*.h)


ifndef VERBOSE

.SILENT:

endif

# Todo: make sources depend on header files.

# Convert *.c filenames to *.o as a list of object files to build.
OBJ = ${C_SOURCES:.c=.o}

.PHONY: run clean

# Clean, build and run.
all: clean os-image run

# Removes all built files.
clean:
	rm -f boot/*.bin -v
	rm -f drivers/*.o -v
	rm -f example/*.bin example/*.o -v
	rm -f kernel/*.bin kernel/lib/*.o kernel/lib/gnu/*.o kernel/*.o -v
	rm -f os-image -v
	rm -f boot/kernel_sectors.inc -v

# --------------------------------------------------------------------------------------------------
# Examples and learning

# A hand-written binary of a trivially valid boot sector.
minimal_example:
	qemu-system-x86_64 -drive file=example/minimal,format=raw -net none

# An empty boot sector which loops forever.
boot_sector: example/boot_sector.bin
	qemu-system-x86_64 -drive file=$<,format=raw -net none

# A simple boot sector that demonstrates addressing.
find_the_byte: example/find_the_byte.bin
	qemu-system-x86_64 -drive file=$<,format=raw -net none

# Printing a message letter-by-letter using BIOS interrupts.
hello_simple: example/hello_simple.bin
	qemu-system-x86_64 -drive file=$<,format=raw -net none

# Printing a message by calling a `print_string` routine.
hello_advanced: example/hello_advanced.bin
	qemu-system-x86_64 -drive file=$<,format=raw -net none

# Other real mode examples:
# - stack_example: a simple boot sector that demonstrates the stack.
# - print_hex_example: runs a routine that prints out the hex value 0x1fb6.
# - segments_example: an example showing some aspects of segment offsetting.
# - disk_load_example: an example loading magic numbers written to disk.
%_example: example/%_example.bin
	qemu-system-x86_64 -drive file=$<,format=raw -net none

# A boot sector that switches from real to protected mode.
boot_to_pm: example/boot_to_pm.bin
	qemu-system-x86_64 -drive file=$<,format=raw -net none

# Compiler/disassembly examples:
# - basic_disassemble: prints out disassembly of a trivial function call.
# - local_var_disassemble: shows disassembly of allocating an integer.
# - calling_disassemble: disassembles the relationship between a function and its caller.
# - string_disassemble: shows storing a string as a pointer to null-terminated char array.
%_disassemble: example/%_disassemble.bin
	ndisasm -b 32 $<

example/%_disassemble.bin: example/%_disassemble.o
	x86_64-elf-ld -m elf_i386 -o $@ -Ttext 0x0 --oformat binary $<

# Kernel code --------------------------------------------------------------------------------------


# Create kernel binary by linking kernel entry code to kernel main.
kernel/kernel.bin: kernel/enter_kernel.o kernel/kernel.o kernel/lib/gnu/ext2.o kernel/lib/gnu/string.o
	x86_64-elf-ld -m elf_i386 -o $@ -T kernel/linker.ld --oformat binary $^ --ignore-unresolved-symbol _GLOBAL_OFFSET_TABLE_


boot/kernel_sectors.inc: kernel/kernel.bin
	@bytes=$$(stat -c%s kernel/kernel.bin) && \
	sectors=$$((($$bytes + 511) / 512)) && \
	echo "%define KERNEL_SECTORS $$sectors" > $@


boot/load_kernel.bin: boot/kernel_sectors.inc


ext2_partition.dd:
	
	dd if=/dev/zero of=ext2_partition.dd bs=1M count=10240

	# Formater l'image en ext2
	mkfs.ext2 ext2_partition.dd


info.txt: ext2_partition.dd

	echo "Wizard Version 0.0.0.1-beta" > info.txt

	# Créer un point de montage
	sudo mkdir -p /mnt/ext2_image

	# Monter l'image ext2
	sudo mount -o loop ext2_partition.dd /mnt/ext2_image

	# Copier le fichier info.txt à la racine de l'image
	sudo cp info.txt /mnt/ext2_image

	# Démonter l'image
	sudo umount /mnt/ext2_image

	# Supprimer le point de montage
	sudo rmdir /mnt/ext2_image


# Create executable image by prepending kernel binary with boot sector.
os-image: boot/load_kernel.bin kernel/kernel.bin

	# Crée une image vide de 100 secteurs
	dd if=/dev/zero of=os-image bs=512 count=100

	# Place le bootloader au début (secteur 0)
	dd if=./boot/load_kernel.bin of=os-image conv=notrunc bs=512 seek=0

	# Place le kernel au secteur 1
	dd if=./kernel/kernel.bin of=os-image conv=notrunc bs=512 seek=1

	# Place le FS au secteur 50
	dd if=./ext2_partition.dd of=os-image conv=notrunc bs=512 seek=50

# Compile assembly sources into binary.
%.bin: %.asm
	nasm $< -f bin -o $@

# Assemble the kernel entry to an object file.
%.o: %.asm
	nasm $< -f elf -o $@

# Compile C sources into object files.
%.o: %.c
	gcc -m32 -ffreestanding -c $< -o $@

# --------------------------------------------------------------------------------------------------

# Run operating system on emulated x86.
run: os-image
	qemu-system-x86_64 -drive file=$<,format=raw
