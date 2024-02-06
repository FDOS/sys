#
# makefile for DOS-C boot
#

!include "../mkfiles/generic.mak"

########################################################################

all:		fat12.bin fat16.bin fat32chs.bin fat32lba.bin oemfat12.bin oemfat16.bin ntfs.bin

fat12.bin:	boot.asm magic.mac $(DEPENDS)
		$(NASM) -DISFAT12 $(NASMBOOTFLAGS) boot.asm -l$*.lst -o$*.bin

fat16.bin:	boot.asm magic.mac $(DEPENDS)
		$(NASM) -DISFAT16 $(NASMBOOTFLAGS) boot.asm -l$*.lst -o$*.bin

fat32chs.bin:	boot32.asm magic.mac $(DEPENDS)
		$(NASM) $(NASMBOOTFLAGS) boot32.asm -l$*.lst -o$*.bin

fat32lba.bin:	boot32lb.asm magic.mac $(DEPENDS)
		$(NASM) $(NASMBOOTFLAGS) boot32lb.asm -l$*.lst -o$*.bin

oemfat12.bin:	oemboot.asm magic.mac $(DEPENDS)
		$(NASM) -DISFAT12 $(NASMBOOTFLAGS) oemboot.asm -l$*.lst -o$*.bin

oemfat16.bin:	oemboot.asm magic.mac $(DEPENDS)
		$(NASM) -DISFAT16 $(NASMBOOTFLAGS) oemboot.asm -l$*.lst -o$*.bin

ntfs.bin:	ntfs.asm $(DEPENDS)
		$(NASM) $(NASMBOOTFLAGS) ntfs.asm -l$*.lst -o$*.bin

########################################################################

clean:
		-$(RM) *.bak *.cod *.crf *.err *.las *.lst *.map *.obj *.xrf

clobber:	clean
		-$(RM) *.bin status.me
