#
# makefile for DOS-C boot
#

!include "../mkfiles/generic.mak"

########################################################################

all:		fat12.bin fat16.bin fat32chs.bin fat32lba.bin oemfat12.bin oemfat16.bin ntfs.bin

fat12.bin:	boot.asm $(DEPENDS)
		$(NASM) -DISFAT12 $(NASMFLAGS) boot.asm -o$*.bin

fat16.bin:	boot.asm $(DEPENDS)
		$(NASM) -DISFAT16 $(NASMFLAGS) boot.asm -o$*.bin

fat32chs.bin:	boot32.asm $(DEPENDS)
		$(NASM) $(NASMFLAGS) boot32.asm -o$*.bin

fat32lba.bin:	boot32lb.asm $(DEPENDS)
		$(NASM) $(NASMFLAGS) boot32lb.asm -o$*.bin

oemfat12.bin:	oemboot.asm $(DEPENDS)
		$(NASM) -DISFAT12 $(NASMFLAGS) oemboot.asm -o$*.bin

oemfat16.bin:	oemboot.asm $(DEPENDS)
		$(NASM) -DISFAT16 $(NASMFLAGS) oemboot.asm -o$*.bin

ntfs.bin:	ntfs.asm $(DEPENDS)
		$(NASM) $(NASMFLAGS) ntfs.asm -o$*.bin

########################################################################

clean:
		-$(RM) *.bak *.cod *.crf *.err *.las *.lst *.map *.obj *.xrf

clobber:	clean
		-$(RM) *.bin status.me
