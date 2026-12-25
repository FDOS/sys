/***************************************************************

                                    sys.h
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
#ifndef _SYS_H_
#define _SYS_H_

#define SYS_VERSION "v3.999"  /* pre release of 4.0 */
#include "config.h"

#ifndef SYS_NAME
#define SYS_NAME "DOS"
#endif


#ifdef _WIN32
#include <windows.h>
#endif
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#ifndef __GNUC__
#include <fcntl.h>
#ifdef _MSC_VER
#include <sys/types.h>
#endif
#include <sys/stat.h>
#ifndef __TURBOC__
#include <sys/utime.h>
#endif
#include <dos.h>
#ifdef __TURBOC__
#include <dir.h>
#endif
#endif /* !__GNUC__ */

#define SYS_MAXPATH   260
#include "portab.h"
#include "algnbyte.h"
#include "device.h"
#include "dcb.h"
#include "fat.h"

#ifdef _WIN32
#include <stdio.h>
#ifndef __WATCOMC__
#include <direct.h>
#endif
#else /* _WIN32 */
/* These definitions deliberately put here instead of
 * #including <stdio.h> to make executable MUCH smaller
 * using [s]printf from prf.c!
 */
extern int VA_CDECL printf(CONST char * fmt, ...);
extern int VA_CDECL sprintf(char * buff, CONST char * fmt, ...);
#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif

#ifdef __GNUC__
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#define O_BINARY 0
#define O_TEXT 0
#define stricmp strcasecmp
#define memicmp strncasecmp
union REGS {
  struct {
    unsigned char al, ah, bl, bh, cl, ch, dl, dh;
  } h;
  struct {
    unsigned short ax, bx, cx, dx, si, di, cflag;
  } x;
};
struct SREGS {
  unsigned short ds, es;
};
struct _diskfree_t {
  unsigned short avail_clusters, sectors_per_cluster, bytes_per_sector;
};

int int86x(int ivec, union REGS *in, union REGS *out, struct SREGS *s);
int int86(int ivec, union REGS *in, union REGS *out);
int intdos(union REGS *in, union REGS *out);
int intdosx(union REGS *in, union REGS *out, struct SREGS *s);
unsigned _dos_allocmem(unsigned size, unsigned *seg);
unsigned _dos_freemem(unsigned seg);
unsigned int _dos_getdiskfree(unsigned int drive,
                              struct _diskfree_t *diskspace);
unsigned _dos_getftime(int handle, unsigned *date, unsigned *time);
unsigned _dos_setftime(int handle, unsigned date, unsigned time);
unsigned _dos_getfileattr(const char *path, unsigned *attributes);
unsigned _dos_setfileattr(const char *path, unsigned attributes);
long filelength(int fhandle);
#endif /* __GNUC__ */

/* int stat(const char *file_name, struct stat *statbuf); ** defined in stat.h along with struct stat */
void setDTA(UBYTE FAR *dta);  /* in diskio_d.c */
#endif /* _WIN32 */
#include <io.h>


extern BYTE pgm[]; /* = "SYS"; */


#ifdef FDCONFIG
int FDKrnConfigMain(int argc, char **argv);
#endif

/* Indicates file system destination currently formatted as */
typedef enum {UNKNOWN=0, FAT12 = 12, FAT16 = 16, FAT32 = 32} FileSystem;

/* Indicates boot managers to add to */
typedef enum {NONE=0, USEBTMGR=1, SYSLINUX=2, FREELDR=3, NTLDR=4, GRUB=5, GRUB2=6} BtMgr;

/* FreeDOS sys, we default to our kernel and load segment, but
   if not found (or explicitly given) support OEM DOS variants
   (such as DR-DOS or a FreeDOS kernel mimicing other DOSes).
   Note: other (especially older) DOS versions expect the boot
   loader to perform particular steps, which we may not do;
   older PC/MS DOS variants may work with the OEM compatible
   boot sector (optionally included).
*/
typedef struct DOSBootFiles {
  const char * kernel;     /* filename boot sector loads and chains to */
  const char * dos;        /* optional secondary file for OS */
  WORD         loadaddr;   /* segment kernel file expects to start at for stdbs */
                           /* or offset to jump into kernel for oem compat bs */
  BOOL         stdbs;      /* use FD boot sector (T) or oem compat one (F) */
  LONG         minsize;    /* smallest dos file can be and be valid, 0=existance optional */
  CONST char  *shell;      /* command interpreter file name, NULL for default, e.g. COMMAND.COM */
  CONST char  *keyword;    /* NULL, or text the end of the kernel file must contain */
  CONST char  *altCfgFile; /* NULL, or file the kernel reads instead of CONFIG.SYS */
} DOSBootFiles;
extern DOSBootFiles bootFiles[];

typedef struct DOSFlavorMsg {
  CONST char *option;    /* name after /OEM:, NULL if not shown/no explicit option */
  int         match;     /* how many characters of option must match */
  CONST char *desc;      /* DOS name(s) shown by help and usage output */
} DOSFlavorMsg;
extern DOSFlavorMsg msgDOS[];
extern CONST int nDOSFlavors;  /* entries in bootFiles and msgDOS */

typedef struct SYSOptions {
  BYTE srcDrive[SYS_MAXPATH];   /* source drive:[path], root assumed if no path */
  BYTE dstDrive;                /* destination drive [STD SYS option] */
  int flavor;                   /* DOS variant we want to boot, default is AUTO/FD */
  DOSBootFiles kernel;          /* file name(s) and relevant data for kernel */
  UBYTE defBootDrive;            /* value stored in boot sector for drive, eg 0x0=A, 0x80=C */
  BOOL ignoreBIOS;              /* true to NOP out boot sector code to get drive# from BIOS */
  BOOL skipBakBSCopy;           /* true to not copy boot sector to backup boot sector */
  BOOL copyKernel;              /* true to copy kernel files */
  BOOL copyShell;               /* true to copy command interpreter */
  BOOL noDefCfgFile;            /* true to skip creating default CONFIG.SYS if needed */
  BOOL writeBS;                 /* true to write boot sector to drive/partition LBA 0 */
  BtMgr addToBtMgr;             /* add entry to existing boot manager */
  BYTE *bsFile;                 /* file name & path to save bs to when saving to file */
  BYTE *bsFileOrig;             /* file name & path to save original bs when backing up */
  BYTE *altBSCode;              /* file name & path for external boot code file */
  BYTE *fnKernel;               /* optional override to source kernel filename (src only) */
  BYTE *fnCmd;                  /* optional override to cmd interpreter filename (src & dst) */
  enum {AUTO=0,LBA,CHS} force;  /* optional force boot sector to only use LBA or CHS */
  BOOL verbose;                 /* show extra (DEBUG) output */
  int bsCount;                  /* how many sectors to read/write */  
  FileSystem fs;                /* current file system, set based on existing BPB not user option */
  ULONG rootSector;             /* obtained from existing BPB, used for updating root directory */
  UCOUNT rootDirSectors;        /* when booting with OEM boot logic with boot files in 1st entries */
} SYSOptions;

/* display program name, version and build date */
void showVersion(int flavor);
/* display how to use and basic help information */
void showHelpAndExit(void);
/* List OEM options supported, I.e. known DOS flavors supported */
void showOemHelpAndExit(void);

/* get and validate arguments */
void initOptions(int argc, char *argv[], SYSOptions *opts);


/* installs boot sector */
void put_boot(SYSOptions *opts);

/* write bs in bsFile to drive's boot record unmodified */
void restoreBS(SYSOptions *opts);
/* write bs in bsFile to drive's boot record updating BPB */
void putBS(SYSOptions *opts);
/* write drive's boot record unmodified to bsFile */
void dumpBS(SYSOptions *opts);

/* copies file (path+filename specified by srcFile) to drive:\filename */
BOOL copy(SYSOptions *opts, const BYTE *source, COUNT drive, const BYTE * filename);
#define COPY_SIZE       0x4000
extern BYTE copybuffer[COPY_SIZE];  /* copy.c's buffer, also used by putboot.c */

/* creates default CONFIG.SYS unless a system configuration file exists */
void createDefaultSystemConfigFiles(SYSOptions *opts);

/* adds basic entry to boot manager configuration file */
BOOL writeBootLoaderEntry(SYSOptions *opts);


/* associate friendly name with index into bootFiles array */
#define OEM_AUTO (-1) /* attempt to guess DOS on source drive */
#ifdef OEM_FILES
#define MSG_BASE   1
#define OEM_CUSTOM 0
#else
#define MSG_BASE   0
#endif
#define OEM_FD       (MSG_BASE+0)  /* standard FreeDOS mode */
#define OEM_EDR      (MSG_BASE+1)  /* DRBIO, DRDOS version of EDR kernel  */
#define OEM_LEDRPACK (MSG_BASE+2)  /* lDOS drload version of EDR kernel */
#define OEM_LEDR     (MSG_BASE+3)  /* lDOS iniload version of EDR kernel */
#define OEM_LMSPACK  (MSG_BASE+4)  /* lDOS drload version of MS-DOS kernel */
#define OEM_LMS      (MSG_BASE+5)  /* lDOS iniload version of MS-DOS kernel */
#define OEM_OPENDOS  (MSG_BASE+6)  /* IBMBIOS, IBMDOS named DR-DOS versions */
#ifdef WITHOEMCOMPATBS
#define OEM_PC       (MSG_BASE+7)  /* use PC-DOS compatible boot sector and names */ 
#define OEM_MS       (MSG_BASE+8)  /* use PC-DOS compatible BS with MS names */
#define OEM_W9x      (MSG_BASE+9)  /* use PC-DOS compatible BS with MS names */
#define OEM_RX       (MSG_BASE+10) /* use PC-DOS compatible BS with RxDOS names */
#define OEM_DRMK     (MSG_BASE+11) /* use PC-DOS compatible BS with Dell Real Mode Kernel names */
#define OEM_META     (MSG_BASE+12)
#else
#define OEM_META     (MSG_BASE+7)  /* use FreeDOS boot sector for METAKERN */
#endif
#ifdef USE_FREELDR
#ifdef METAKERN
#define OEM_FLDR     (OEM_META+1)  /* use FreeLoader - Reactos compatible mode */
#else
#define OEM_FLDR     (OEM_META+0)
#endif
#ifdef USE_NTLDR
#define OEM_NLDR     (OEM_FLDR+1)  /* use NTLoader - MS Windows NT 3,4,5 mode */
#define OEM_NMGR     (OEM_FLDR+2)  /* use BootManager - MS Windows NT 6,7 mode */
#endif
#endif


#endif /* _SYS_H_ */
