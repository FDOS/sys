/***************************************************************

                                    diskio_d.c
                                    DOS-C

                            sys utility for DOS-C

                             Copyright (c) 1991
                             Pasquale J. Villani
                             All Rights Reserved

 This file is part of DOS-C.

 DOS-C is free software; you can redistribute it and/or modify it under the
 terms of the GNU General Public License as published by the Free Software
 Foundation; either version 2, or (at your option) any later version.

 DOS-C is distributed in the hope that it will be useful, but WITHOUT ANY
 WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 details.

 You should have received a copy of the GNU General Public License along with
 DOS-C; see the file COPYING.  If not, write to the Free Software Foundation,
 675 Mass Ave, Cambridge, MA 02139, USA.

***************************************************************/

#include "sys.h"
#include "diskio.h"

void reset_drive(int DosDrive);
int generic_block_ioctl(unsigned drive, unsigned cx, unsigned char *par);

#ifdef __GNUC__

int int86x(int ivec, union REGS *in, union REGS *out, struct SREGS *s)
{
  /* must save sp for int25/26 */
  asm("mov %7, %%cs:(1f+1); jmp 0f; 0:"
      "mov %%di, %%dx; mov %%sp, %%di;"
      "push %%di; push %%di;"
      /* push twice to work both for int 25h/26h and int 21h */
      "1:int $0x00; pop %%di; pop %%di;"
      /* second pop always reads the correct SP value.
         the first pop may read the FL left on stack. */
      "mov %%di, %%sp; sbb %0, %0" :
      "=r"(out->x.cflag),
      "=a"(out->x.ax), "=b"(out->x.bx), "=c"(out->x.cx), "=d"(out->x.dx),
      "=e"(s->es), "=Rds"(s->ds) :
      "q"((unsigned char)ivec), "a"(in->x.ax), "b"(in->x.bx),
      "c"(in->x.cx), "D"(in->x.dx), "S"(in->x.si), "e"(s->es),
      "Rds"(s->ds)
       :
      "cc", "memory");
  return out->x.ax;
}

int int86(int ivec, union REGS *in, union REGS *out)
{
  struct SREGS sr;
  /* we need to ensure DS and ES are initialized to our data segment */
  unsigned short ds;
  asm volatile("mov %%ds, %0" : "=r"(ds));
  sr.ds = sr.es = ds;
  return int86x(ivec, in, out, &sr);
}

int intdos(union REGS *in, union REGS *out)
{
  return int86(0x21, in, out);
}

int intdosx(union REGS *in, union REGS *out, struct SREGS *s)
{
  asm("push %%ds; mov %%bx, %%ds; int $0x21; pop %%ds; sbb %0, %0":
      "=r"(out->x.cflag), "=a"(out->x.ax) :
      "a"(in->x.ax), "c"(in->x.cx), "d"(in->x.dx),
      "D"(in->x.di), "S"(in->x.si), "b"(s->ds), "e"(s->es) :
      "cc", "memory");
  return out->x.ax;
}

unsigned _dos_allocmem(unsigned size, unsigned *seg)
{
  union REGS in, out;
  in.h.ah = 0x48;
  in.x.bx = size;
  unsigned ret = intdos(&in, &out);
  if (!out.x.cflag)
  {
    *seg = ret;
    ret = 0;
  }
  return ret;
}

unsigned _dos_freemem(unsigned seg)
{
  union REGS in, out;
  struct SREGS s;
  in.h.ah = 0x49;
  s.es = seg;
  return intdosx(&in, &out, &s);
}

unsigned int _dos_getdiskfree(unsigned int drive,
                              struct _diskfree_t *diskspace)
{
  union REGS in, out;
  in.x.ax = 0x3600;
  in.x.dx = drive;
  unsigned ret = intdos(&in, &out);
  diskspace->avail_clusters = out.x.bx;
  diskspace->sectors_per_cluster = out.x.dx;
  diskspace->bytes_per_sector = out.x.cx;
  return ret;
}

/* get file date and time, returns 0 on success else DOS error code */
unsigned _dos_getftime(int handle, unsigned *date, unsigned *time)
{
  union REGS r;
  r.x.ax = 0x5700;
  r.x.bx = handle;
  intdos(&r, &r);
  if (r.x.cflag)
    return r.x.ax;
  *date = r.x.dx;
  *time = r.x.cx;
  return 0;
}

/* set file date and time, returns 0 on success else DOS error code */
unsigned _dos_setftime(int handle, unsigned date, unsigned time)
{
  union REGS r;
  r.x.ax = 0x5701;
  r.x.bx = handle;
  r.x.cx = time;
  r.x.dx = date;
  intdos(&r, &r);
  return r.x.cflag ? r.x.ax : 0;
}

/* get file attributes, returns 0 on success else DOS error code */
unsigned _dos_getfileattr(const char *path, unsigned *attributes)
{
  union REGS r;
  struct SREGS sr;
  r.x.ax = 0x4300;
  r.x.dx = FP_OFF(path);
  sr.ds = FP_SEG(path);
  intdosx(&r, &r, &sr);
  if (r.x.cflag)
    return r.x.ax;
  *attributes = r.x.cx;
  return 0;
}

/* set file attributes, returns 0 on success else DOS error code */
unsigned _dos_setfileattr(const char *path, unsigned attributes)
{
  union REGS r;
  struct SREGS sr;
  r.x.ax = 0x4301;
  r.x.cx = attributes;
  r.x.dx = FP_OFF(path);
  sr.ds = FP_SEG(path);
  intdosx(&r, &r, &sr);
  return r.x.cflag ? r.x.ax : 0;
}

long filelength(int fhandle)
{
  long ret = lseek(fhandle, 0, SEEK_END);
  lseek(fhandle, 0, SEEK_SET);
  return ret;
}

struct find_t {
  char reserved[21];
  unsigned char attrib;
  unsigned short wr_time;
  unsigned short wr_date;
  unsigned long size;
  char filename[13];
};
#define _A_NORMAL 0x00
#define _A_HIDDEN 0x02
#define _A_SYSTEM 0x04

int _dos_findfirst(const char *file_name, unsigned int attr,
                   struct find_t *find_tbuf)
{
  union REGS in, out;
  struct SREGS sr;
  setDTA((UBYTE FAR *)find_tbuf);
  in.h.ah = 0x4e;
  in.x.dx = FP_OFF(file_name);
  in.x.cx = attr;
  sr.ds = FP_SEG(file_name);
  intdosx(&in, &out, &sr);
  if (out.x.cflag)
    return out.x.ax;
  /* memcpy(find_tbuf, (void *)0x80, sizeof(*find_tbuf)); */
	/* did set DTA to find_tbuf prior */
  return 0;
}
#endif

#ifdef __WATCOMC__
#pragma aux reset_drive "*_" = \
      "push ds" \
      "inc dx" \
      "mov ah, 0xd" \
      "int 0x21" \
      "mov ah,0x32" \
      "int 0x21" \
      "pop ds" \
      __parm [__dx] \
      __modify [__ax __bx];

#pragma aux generic_block_ioctl = \
      "mov ax, 0x440d" \
      "int 0x21" \
      "sbb ax, ax" \
      __value [__ax] \
      __parm [__bx] [__cx] [__dx]; /* BH must be 0 for lock! */


int absread(int DosDrive, int nsects, int foo, void *diskReadPacket);
#pragma aux absread =  \
      "push bp"           \
      "int 0x25"          \
      "sbb ax, ax"        \
      "popf"              \
      "pop bp"            \
      __parm [__ax] [__cx] [__dx] [__bx] \
      __modify [__si __di] \
      __value [__ax];

int abswrite(int DosDrive, int nsects, int foo, void *diskReadPacket);
#pragma aux abswrite =  \
      "push bp"           \
      "int 0x26"          \
      "sbb ax, ax"        \
      "popf"              \
      "pop bp"            \
      __parm [__ax] [__cx] [__dx] [__bx] \
      __modify [__si __di] \
      __value [__ax];

int fat32readwrite(int DosDrive, void *diskReadPacket, unsigned intno);
#pragma aux fat32readwrite =  \
      "mov ax, 0x7305"    \
      "mov cx, 0xffff"    \
      "int 0x21"          \
      "sbb ax, ax"        \
      __parm [__dx] [__bx] [__si] \
      __modify [__cx __dx __si]   \
      __value [__ax];

#else

#if defined(__DMC__)

int int2526readwrite(int DosDrive, void *diskReadPacket, unsigned intno)
{
  int ret;
  __asm
  {
    push si
    push di
    push bp
    mov al, byte ptr DosDrive
    mov bx, diskReadPacket
    mov cx, 0xffff
    cmp word ptr intno, 0x25
    jne do_write
    int 0x25
    jmp short done
do_write:
    int 0x26
done:
    sbb ax, ax          ; CF set on error: ax = -1, else 0
    popf                ; drop the flags INT 25h/26h left on the stack
    pop bp
    pop di
    pop si
    mov ret, ax
  }
  return ret;
}

#define absread(DosDrive, foo, cx, diskReadPacket) \
int2526readwrite(DosDrive, diskReadPacket, 0x25)

#define abswrite(DosDrive, foo, cx, diskReadPacket) \
int2526readwrite(DosDrive, diskReadPacket, 0x26)

#elif !defined(__TURBOC__)

int int2526readwrite(int DosDrive, void *diskReadPacket, unsigned intno)
{
  union REGS regs;
  struct SREGS sregs;
  /* need far pointer for MSC's FP_SEG/FP_OFF, but can't just
     cast as other compilers need it to be a value we can take address of */
  void FAR *packet = diskReadPacket;

  regs.h.al = (BYTE) DosDrive;
  regs.x.bx = FP_OFF(packet);
  regs.x.cx = 0xffff;
  sregs.ds = FP_SEG(packet);

  int86x(intno, &regs, &regs, &sregs);
  return regs.x.cflag ? -1 : 0;
}

#define absread(DosDrive, foo, cx, diskReadPacket) \
int2526readwrite(DosDrive, diskReadPacket, 0x25)

#define abswrite(DosDrive, foo, cx, diskReadPacket) \
int2526readwrite(DosDrive, diskReadPacket, 0x26)

#endif

int fat32readwrite(int DosDrive, void *diskReadPacket, unsigned intno)
{
  union REGS regs;
  struct SREGS sregs;
  void far *packet = diskReadPacket;  /* see int2526readwrite() */

  regs.x.ax = 0x7305;
  regs.h.dl = DosDrive;
  regs.x.bx = FP_OFF(packet);
  regs.x.cx = 0xffff;
  regs.x.si = intno;
  sregs.ds = FP_SEG(packet);
  int86x(0x21, &regs, &regs, &sregs);

  return regs.x.cflag;
} /* fat32readwrite */

#endif

int MyAbsReadWrite(int DosDrive, int count, ULONG sector, void *buffer,
                   int write)
{
  struct {
    unsigned long sectorNumber;
    unsigned short count;
    void far *address;
  } diskReadPacket;

  diskReadPacket.sectorNumber = sector;
  diskReadPacket.count = count;
  diskReadPacket.address = buffer;

  if ((!write && absread(DosDrive, -1, -1, &diskReadPacket) == -1)
      || (write && abswrite(DosDrive, -1, -1, &diskReadPacket) == -1))
  {
#ifdef WITHFAT32
    return fat32readwrite(DosDrive + 1, &diskReadPacket, write);
#else
    return 0xff;
#endif
  }
  return 0;
} /* MyAbsReadWrite */


#ifdef __WATCOMC__

/* some non-conforming functions to make the executable smaller */
int open(const char *pathname, int flags, ...)
{
  int handle;
  int result = (flags & O_CREAT ?
                _dos_creat(pathname, _A_NORMAL, &handle) :
                _dos_open(pathname, flags & (O_RDONLY | O_WRONLY | O_RDWR),
                          &handle));

  return (result == 0 ? handle : -1);
}

int read(int fd, void *buf, unsigned count)
{
  unsigned bytes;
  int result = _dos_read(fd, buf, count, &bytes);

  return (result == 0 ? bytes : -1);
}

int write(int fd, const void *buf, unsigned count)
{
  unsigned bytes;
  int result = _dos_write(fd, buf, count, &bytes);

  return (result == 0 ? bytes : -1);
}
#endif

/* To avoid corrupting argv we need to change default DTA (disk 
   transfer address) to somewhere else than default PSP:0x80 which
   is also where argv resides.  Avoid placing on stack as if not
   restored then next call will randomly overwrite whatever is on
   the stack, and it may cause stack overflow.
   Only FindFirst currently uses DTA, if others add a static buffer.
 */
/* static UBYTE DOS_DTA[128]; */

void setDTA(UBYTE FAR *dta)
{
  union REGS in;
  struct SREGS sr;
  in.h.ah = 0x1A;	/* set DTA */
  in.x.dx = FP_OFF(dta);
  sr.ds = FP_SEG(dta);
  sr.es = sr.ds;
  intdosx(&in, &in, &sr);
}

/* stat() - only the st_size field is used */
#if defined(__WATCOMC__) || defined(__GNUC__)
int stat(const char *file_name, struct stat *statbuf)
{
  static struct find_t find_tbuf;  /* static: the DTA is left pointing at it */

  int ret = _dos_findfirst(file_name, _A_NORMAL | _A_HIDDEN | _A_SYSTEM, &find_tbuf);
  statbuf->st_size = (off_t)find_tbuf.size;
  /* statbuf->st_attr = (ULONG)find_tbuf.attrib; */
  return ret;
}
#elif defined(__TURBOC__)
/* replace Borland stat with one that uses static buffer for DTA */
#ifndef _RTLENTRY
#define _RTLENTRY _Cdecl
#endif
#ifdef __BORLANDC__
#define STAT_CONST const
#else /* TURBO C uses only char * for file_name */
#define STAT_CONST
#endif
int _RTLENTRY stat(STAT_CONST char *file_name, struct stat *statbuf)
{
  static struct ffblk ff;  /* static as the DTA is left pointing at it */

  int ret = findfirst(file_name, &ff, FA_HIDDEN | FA_SYSTEM);
  statbuf->st_size = ff.ff_fsize;
  return ret;
}

#if defined(__BORLANDC__) && __BORLANDC__ >= 0x452
/* Borland 4.5 argv processing require abort() */
void _RTLENTRY abort(void)
{
  _exit(3);
}
#endif
#endif


#ifndef __WATCOMC__

BOOL haveLBA(void)
{
  union REGS r;
  struct SREGS sr;
  r.x.ax = 0x4100;
  r.x.bx = 0x55AA;
  r.h.dl = 0x80;
  sr.ds = 0x40;
  /* ds = 40h is to work around a Xi8088 ROM-BIOS bug,
      refer to https://github.com/FDOS/kernel/issues/156
      and https://www.bttr-software.de/forum/forum_entry.php?id=21275 */
  int86x(0x13, &r, &r, &sr);
  return r.x.bx == 0xAA55 && r.x.cx & 1;
}

void reset_drive(int DosDrive)
{
  union REGS regs;

  regs.h.ah = 0xd;
  intdos(&regs, &regs);
  regs.h.ah = 0x32;
  regs.h.dl = DosDrive + 1;
#ifdef _MSC_VER
  {
    /* DPB returned in DS:BX, but MSC's intdos does not restore DS */
    struct SREGS sregs;
    segread(&sregs);
    intdosx(&regs, &regs, &sregs);
  }
#else
  intdos(&regs, &regs);
#endif
} /* reset_drive */

int generic_block_ioctl(unsigned drive, unsigned cx, unsigned char *par)
{
  union REGS regs;

  regs.x.ax = 0x440d;
  regs.x.cx = cx;
  regs.x.dx = (unsigned)par;
  regs.x.bx = drive; /* BH must be 0 for lock! */
  intdos(&regs, &regs);
  return regs.x.cflag;
} /* generic_block_ioctl */

#endif


void lockDrive(unsigned drive)
{
  generic_block_ioctl(drive + 1, 0x84a, NULL);
  reset_drive(drive);
}

void unLockDrive(unsigned drive)
{
  reset_drive(drive);
  generic_block_ioctl(drive + 1, 0x86a, NULL);
}

int getDeviceParms(unsigned drive, FileSystem fs, unsigned char *buffer)
{
  return generic_block_ioctl(drive + 1, (fs==FAT32)?0x4860:0x860, buffer);
}
