; exfat.asm - exFAT boot sector
;
; Empty boot sector as place holder to allow building/testing with USE_EXFAT defined
;
; nasm -f bin exfat.asm -o exfat.bin

        org     0x7c00
        times   510 db 0
        dw      0xAA55
