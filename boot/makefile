#
# makefile for DOS-C boot
#

!include "../mkfiles/generic.mak"

########################################################################

all:		fat12.bin fat16.bin fat32chs.bin fat32lba.bin oemfat12.bin oemfat16.bin ntfs.bin

fat12.bin:	boot.asm magic.mac $(DEPENDS)
		$(NASM) -DISFAT12 $(NASMBOOTFLAGS) boot.asm -lfat12.lst -ofat12.bin

fat16.bin:	boot.asm magic.mac $(DEPENDS)
		$(NASM) -DISFAT16 $(NASMBOOTFLAGS) boot.asm -lfat16.lst -ofat16.bin

fat32chs.bin:	boot32.asm magic.mac $(DEPENDS)
		$(NASM) $(NASMBOOTFLAGS) boot32.asm -lfat32chs.lst -ofat32chs.bin

fat32lba.bin:	boot32lb.asm magic.mac $(DEPENDS)
		$(NASM) $(NASMBOOTFLAGS) boot32lb.asm -lfat32lba.lst -ofat32lba.bin

oemfat12.bin:	oemboot.asm magic.mac $(DEPENDS)
		$(NASM) -DISFAT12 $(NASMBOOTFLAGS) oemboot.asm -loemfat12.lst -ooemfat12.bin

oemfat16.bin:	oemboot.asm magic.mac $(DEPENDS)
		$(NASM) -DISFAT16 $(NASMBOOTFLAGS) oemboot.asm -loemfat16.lst -ooemfat16.bin

ntfs.bin:	ntfs.asm $(DEPENDS)
		$(NASM) $(NASMBOOTFLAGS) ntfs.asm -lntfs.lst -ontfs.bin

########################################################################

clean:
		-$(RM) *.bak *.cod *.crf *.err *.las *.lst *.map *.obj *.xrf

clobber:	clean
		-$(RM) *.bin status.me
