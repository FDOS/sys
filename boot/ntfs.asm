; ntfs.asm - NTFS boot sector
;
; placeholder to allow building/testing when WITHNTFS is defined
;
; nasm -f bin ntfs.asm -o ntfs.bin

        org     0x7c00
        times   510 db 0
        dw      0xAA55
