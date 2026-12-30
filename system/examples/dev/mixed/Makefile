mixed.d2: main.o sum.o
	$(LD) $^ --symbols -o $@
main.o: main.c
	$(CC) -c $< -o $@
sum.o: sum.asm
	$(AS) -c $< -o $@
