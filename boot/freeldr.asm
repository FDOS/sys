; freeldr.asm - FreeLDR (ReactOS) boot sector
;
; Empty boot sector as place holder to allow building/testing with USE_FREELDR defined
;
; nasm -f bin freeldr.asm -o freeldr.bin

        org     0x7c00
        times   510 db 0
        dw      0xAA55
