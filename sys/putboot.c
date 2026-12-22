/***************************************************************

                                    putboot.c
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

#include "fat12com.h"
#include "fat16com.h"
#ifdef WITHFAT32
#include "fat32chs.h"
#include "fat32lba.h"
#endif
#ifdef WITHEXFAT
#include "exfat.h"
#endif
#ifdef WITHOEMCOMPATBS
#include "oemfat12.h"
#include "oemfat16.h"
#endif
#ifdef WITHNTFS
#include "ntfs.h"
#endif
#ifdef USE_FREELDR
#include "freeldr.h"
#endif


#define SEC_SIZE        512


struct bootsectortype {
  UBYTE bsJump[3];
  char OemName[8];
  UWORD bsBytesPerSec;
  UBYTE bsSecPerClust;
  UWORD bsResSectors;
  UBYTE bsFATs;
  UWORD bsRootDirEnts;
  UWORD bsSectors;
  UBYTE bsMedia;
  UWORD bsFATsecs;
  UWORD bsSecPerTrack;
  UWORD bsHeads;
  ULONG bsHiddenSecs;
  ULONG bsHugeSectors;
  UBYTE bsDriveNumber;
  UBYTE bsReserved1;
  UBYTE bsBootSignature;
  ULONG bsVolumeID;
  char bsVolumeLabel[11];
  char bsFileSysType[8];
};

struct bootsectortype32 {
  UBYTE bsJump[3];
  char OemName[8];
  UWORD bsBytesPerSec;
  UBYTE bsSecPerClust;
  UWORD bsResSectors;
  UBYTE bsFATs;
  UWORD bsRootDirEnts;
  UWORD bsSectors;
  UBYTE bsMedia;
  UWORD bsFATsecs;
  UWORD bsSecPerTrack;
  UWORD bsHeads;
  ULONG bsHiddenSecs;
  ULONG bsHugeSectors;
  ULONG bsBigFatSize;
  UBYTE bsFlags;
  UBYTE bsMajorVersion;
  UWORD bsMinorVersion;
  ULONG bsRootCluster;
  UWORD bsFSInfoSector;
  UWORD bsBackupBoot;
  ULONG bsReserved2[3];
  UBYTE bsDriveNumber;
  UBYTE bsReserved3;
  UBYTE bsExtendedSignature;
  ULONG bsSerialNumber;
  char bsVolumeLabel[11];
  char bsFileSystemID[8];
};


#define SBOFFSET        11
#define SBSIZE          (sizeof(struct bootsectortype) - SBOFFSET)
#define SBSIZE32        (sizeof(struct bootsectortype32) - SBOFFSET)

/* essentially - verify alignment on byte boundaries at compile time  */
struct VerifyBootSectorSize {
  char failure1[sizeof(struct bootsectortype) == 62 ? 1 : -1];
  char failure2[sizeof(struct bootsectortype) == 62 ? 1 : 0];
/* (Watcom has a nice warning for this, by the way) */
};


#ifdef DDEBUG
VOID dump_sector(unsigned char far * sec)
{
  COUNT x, y;
  char c;

  for (x = 0; x < 32; x++)
  {
    printf("%03X  ", x * 16);
    for (y = 0; y < 16; y++)
    {
      printf("%02X ", sec[x * 16 + y]);
    }
    for (y = 0; y < 16; y++)
    {
      c = sec[x * 16 + y];
      if (isprint(c))
        printf("%c", c);
      else
        printf(".");
    }
    printf("\n");
  }

  printf("\n");
}

#endif


typedef enum {read_bs = 0, write_bs = 1} readWriteMode;

/* reads or writes boot sector (1st SEC_SIZE bytes) from file */
static void read_write_BS_file(const char *bsFile, UBYTE *bootsector, readWriteMode mode)
{
  if (bsFile != NULL)
  {
    int fd;

#ifdef DEBUG
    printf("%s bootsector %s file %s\n", mode?"writing":"reading", mode?"to":"from", bsFile);
#endif

    /* open boot sector file */
    if (mode == write_bs) 
      /* create if not exists but don't truncate so only 1st SEC_SIZE bytes overwritten */
      fd = open(bsFile, O_WRONLY | O_CREAT | O_BINARY, S_IREAD | S_IWRITE);
    else /* read mode, file must exist */
    /* open boot sector file, it must exists */
        fd = open(bsFile, O_RDONLY | O_BINARY);
    if (fd < 0)
    {
      printf("%s: can't open\"%s\"\nDOS errnum %d", pgm, bsFile, errno);
      exit(1);
    }
    /* read/write only SEC_SIZE bytes to support reading/writing from both
       boot sector files and raw disk images
    */
    if (((mode == write_bs)?write(fd, bootsector, SEC_SIZE):read(fd, bootsector, SEC_SIZE)) != SEC_SIZE)
    {
      printf("%s: failed to %s %u bytes from %s\n", pgm, mode?"write":"read", SEC_SIZE, bsFile);
      close(fd);
      /* unlink(bsFile); don't delete in case was image */
      exit(1);
    }
    /* we are done, so close file */
    close(fd);
  }
}

/* reads in boot sector (1st SEC_SIZE bytes) from file */
#define readBS(bsFile, bootsector) read_write_BS_file(bsFile, bootsector, read_bs)
/* write bootsector to file bsFile */
#define saveBS(bsFile, bootsector) read_write_BS_file(bsFile, bootsector, write_bs)


/* reads or writes boot sector (1st SEC_SIZE bytes) to/from drive */
void read_write_BS_drive(unsigned drive, UBYTE *bootsector, readWriteMode mode, ULONG sector)
{
  #ifdef DEBUG
  const char *msg = "%s sector %lu on drive %c:\n";

  if (mode==write_bs)
  {
    printf(msg, "Writing to", sector, drive + 'A');
    #ifdef DDEBUG
    dump_sector(bootsector);
    #endif
  }
  #endif

  /* obtain exclusive access to drive */
  lockDrive(drive);

  /* read/write bootsector to drive */
  if (MyAbsReadWrite(drive, 1, sector, bootsector, (mode==write_bs)?1:0) != 0)
  {
    printf("%s: failed to %s sector %lu on drive %c:\n", pgm, (mode==write_bs)?"write":"read", sector, drive + 'A');
    exit(1);
  }

  /* release lock */
  unLockDrive(drive);

  #ifdef DEBUG
  if (mode==read_bs)
  {
    printf(msg, "Read from", sector, drive + 'A');
    #ifdef DDEBUG
    dump_sector(bootsector);
    #endif
  }
  #endif
}

/* reads in boot sector (1st SEC_SIZE bytes) from drive */
#define readDriveBS(drive, bootsector) read_write_BS_drive(drive, bootsector, read_bs, 0)
/* write bootsector to (1st SEC_SIZE bytes) of drive */
#define saveDriveBS(drive, bootsector) read_write_BS_drive(drive, bootsector, write_bs, 0)

/* writes boot sector to backup location on drive */
void saveDriveBackupBS(SYSOptions *opts, UBYTE *bootsector)
{
#ifdef WITHFAT32
    /* for FAT32, we need to update the backup copy as well */
    /* unless user has asked us not to, eg for better dual boot support */
    /* Note: assuming sectors 1-5 (FSINFO+additional boot code) & 7-11 (backup copy) 
       are properly setup by prior format and need no modification
       [technically freespace, etc. should be updated]
    */
    if (opts->fs == FAT32)
    {
      struct bootsectortype32 *bs32 = (struct bootsectortype32 *)bootsector;
      if (opts->verbose)
        printf("Writing backup bootsector to sector %d\n", bs32->bsBackupBoot);
      read_write_BS_drive(opts->dstDrive, bootsector, write_bs, bs32->bsBackupBoot);
    }
#endif 
}



static void setFilename(UBYTE *buffer, char const *filename)
{
  int i;
  /* pad with spaces, if name.ext is less than 8.3 blanks filled with spaces */
  memset(buffer, ' ', 11);
  /* copy over up to 8 characters of filename and 3 characters of extension */
  for (i = 0; *filename && (*filename != '.'); i++, filename++)
    if (i<FNAME_SIZE) buffer[i] = (UBYTE)toupper(*filename);
  if (*filename == '.')
  {
    filename++; /* skip past . */
    for (i = 8; (i < 11) && *filename; i++, filename++)
      buffer[i] = (UBYTE)toupper(*filename);
  }  
}

#ifdef WITHOEMCOMPATBS

/* prints a string in 83 format padded with spaces */
static void printFilename(BYTE *n)
{
  BYTE fname[12];
  memcpy(fname, n, 11);
  fname[11] = '\0';
  printf("{%s}\n", fname);
}

/* Root directory access one entry at a time through a one sector cache,
   so the whole root directory need not be in memory.
 */
static struct {
  BYTE buf[SEC_SIZE];
  ULONG sect;                   /* sector number in buf, 0 = none */
  BOOL dirty;
} dircache;

#define ENTRIES_PER_SECT (SEC_SIZE / DIRENT_SIZE)  /* 512 / 32 = 16 */

static int cacheFlush(SYSOptions *opts)
{
  if (dircache.dirty)
  {
    if (MyAbsReadWrite(opts->dstDrive, 1, dircache.sect, dircache.buf, 1) != 0)
      return -1;
    dircache.dirty = FALSE;
  }
  return 0;
}

/* returns pointer to root directory entry ndx in the cache, NULL on error 
   if ndx is not in cache then flushes cache and loads new root directory sector
 */
static struct dirent *cachedEntry(SYSOptions *opts, unsigned ndx)
{
  ULONG sect = opts->rootSector + (ndx / ENTRIES_PER_SECT); /* determine sector that holds this ndx */
  if (sect != dircache.sect)  /* if not our currently cached one, then flush and load it */
  {
    if ((cacheFlush(opts) != 0) || (MyAbsReadWrite(opts->dstDrive, 1, sect, dircache.buf, 0) != 0))
    {
      /* error writing changes or reading sectory with entry */
      dircache.sect = 0;
      return NULL;
    }
    dircache.sect = sect;
    /* dircache.dirty = FALSE; done in flush since only 1 cache buffer */
  }
  return (struct dirent *)dircache.buf + (ndx % ENTRIES_PER_SECT);
}

/* copy entry src over entry dst (both root directory indices, 0=first) 
   Warning: will overwrite without checking dstNdx and does not mark freed srcNdx
 */
static int rootDirCopy(SYSOptions *opts, unsigned dstNdx, unsigned srcNdx)
{
  BYTE tmp[DIRENT_SIZE];
  struct dirent *dir;
  if ((dir = cachedEntry(opts, srcNdx)) == NULL)
    return -1;
  memcpy(tmp, dir, DIRENT_SIZE);
  if ((dir = cachedEntry(opts, dstNdx)) == NULL)
    return -1;
  memcpy(dir, tmp, DIRENT_SIZE);
  dircache.dirty = TRUE;
  return 0;
}

/* mark root directory entry ndx deleted */
static int rootDirDelete(SYSOptions *opts, unsigned ndx)
{
  struct dirent *dir;
  if ((dir = cachedEntry(opts, ndx)) == NULL)
    return -1;
  *(UBYTE *)dir->dir_name = (UBYTE)EXT_DELETED;
  dircache.dirty = TRUE;
  return 0;
}

#define IS_DELETED(d)      (*(UBYTE *)(d)->dir_name == (UBYTE)EXT_DELETED)
#define IS_LFN(d)          ((d)->dir_attrib == D_LFN && !IS_DELETED(d))
#define IS_VOLUME_LABEL(d) ((d)->dir_attrib & D_VOLID)

/* Index of the file entry (not deleted, LFN part or label) whose 8.3 name
   is fname, searching from index start up to end; 
   Returns 0 if found, -1 if not found, -2 on a read error.
   Warning: sfNdx, lfnNdx, and dir values are unspecified unless returns 0
 */
static int rootDirEntry(SYSOptions *opts, unsigned start, const UBYTE *fname, 
                        unsigned *sfnNdx, unsigned *lfnNdx, struct dirent *entry)
{
  struct dirent *dir;
  unsigned i;
  unsigned stop = opts->rootDirSectors * ENTRIES_PER_SECT; /* max possible */
  for (i = start; i < stop; i++)
  {
    if ((dir = cachedEntry(opts, i)) == NULL)
      return -2; /* error reading */
      
    if (*(dir->dir_name) == '\0')
      break; /* end of directory, fname not found */
      
    if (IS_DELETED(dir) || IS_VOLUME_LABEL(dir))
      continue; /* ignore entry and proceed to next */
      
    if (memcmp(dir->dir_name, fname, 11) == 0) 
    {
      /* save entry */
      if (entry) memcpy(entry, dir, DIRENT_SIZE);

      /* we know our SFN index, now traverse backwards to see if LFN indices */
      if (sfnNdx) *sfnNdx = i;
      for ( ; i > 0; i--)
      {
        if ((dir = cachedEntry(opts, i-1)) == NULL)
          return -2; /* error reading */
        if (!IS_LFN(dir)) break;
      }
      if (lfnNdx) *lfnNdx = i;
      
      return 0;
    }
  }
  return -1;
}

/* returns how many directory entries a file uses */
static int rootDirEntriesCount(SYSOptions *opts, unsigned start)
{
  struct dirent *dir;
  unsigned i;
  unsigned stop = opts->rootDirSectors * ENTRIES_PER_SECT; /* max possible */
  for (i = start; i < stop; i++)
  {
    if ((dir = cachedEntry(opts, i)) == NULL)
      return -2; /* error reading */
      
    if (!IS_LFN(dir)) break;
  }
  return (i - start) + 1; /* there is always at least 1 entry */
}


/* we copy the system file's directory entries when checking and note
   their old spots so we can mark free, we then see how many spots we
   need for the file(s) currently in the 1st two entries, and mark 
   if we need to flag as free additional entries after moving them.
 */
static struct dirent system_file_entry[2];
static struct {
  unsigned origsystemndx[2]; /* start index to mark directory entry as free */
  unsigned tofreecount[2];   /* how many consecutive entries to mark free */
  unsigned moveto[2];        /* where to place directory entries */
  unsigned movecount[2];     /* how many consecutive entries to move */
  unsigned vacate;           /* entries 0..vacate-1 are moved or freed, 0 = nothing to do */
} indices = { 0 };

/* index of system file n's SFN entry */
#define SFN_NDX(n) (indices.origsystemndx[n] + indices.tofreecount[n] - 1)


/* find SFN entry for fname (assumed FCB 83 format), 
   returns 0 and sets ndx >= 0 if found
   returns -1 if not found, -2 on error reading
 */
static int getDirectoryInfo(SYSOptions *opts, const UBYTE *fname, unsigned ndx)
{
  unsigned sfnNdx;
  unsigned lfnNdx;
  int ret = rootDirEntry(opts, 0, fname, &sfnNdx, &lfnNdx, system_file_entry+ndx);
  if (ret != 0) return ret;

  indices.origsystemndx[ndx] = lfnNdx;
  indices.tofreecount[ndx] = sfnNdx - lfnNdx + 1;
  return 0;
}

/* returns first matching entry for count consecutive free entries, -1 if none, -2 read error */
static long findFreeEntries(SYSOptions *opts, unsigned startNdx, unsigned count)
{
  struct dirent *dir;
  unsigned i;
  unsigned freeNdxCount = 0;
  unsigned stop = opts->rootDirSectors * ENTRIES_PER_SECT; /* max possible */
  for (i = startNdx; i < stop; i++)
  {
    if ((dir = cachedEntry(opts, i)) == NULL)
      return -2; /* error reading */
      
    if (*(dir->dir_name) == '\0')
    {
      /* end of directory, all entries from here on are unused, so enough
         if the free entries just before it plus the rest are enough */
      if (freeNdxCount + (stop - i) >= count) return (long)(i - freeNdxCount);
      break; /* nope, no go */
    }
      
    if (IS_DELETED(dir))
    {
      freeNdxCount++;
      if (freeNdxCount >= count) return (long)(i + 1 - count);
    } 
    else 
    {
      freeNdxCount = 0;
    }    
  }
  return -1; /* none found */
}

/* Fills in plan for making the kernel (BIOS) file root directory entry 0
 * and the DOS file (dname, NULL if none) entry 1.  Returns 0 if it can be
 * done, 1 if not (message shown), -1 on a disk error.
 */
static int verifyRootDirFixupPossible(SYSOptions *opts, const UBYTE *kname, const UBYTE *dname)
{
  struct dirent *dir;
  unsigned n, count, last;
  long ndx;
  int ret;

  /* we need to lookup the kernel and dos file names to find where they are in the
     root directory (indices).
     we need to determine how many initial entries need moving (1,2,+) corresponding
     to if we have a LFN filenames along with SFN entries or not
   */

  if ((ret = getDirectoryInfo(opts, kname, 0)) == 0 && dname != NULL)
    ret = getDirectoryInfo(opts, dname, 1);
  if (ret == -1)
    printf("%s: %s not found in root directory\n", pgm,
           indices.tofreecount[0] ? opts->kernel.dos : opts->kernel.kernel);
  if (ret != 0) return (ret == -1)?1:-1;

  /* already in place, nothing to do (vacate stays 0) */
  if ((SFN_NDX(0) == 0) && ((dname == NULL) || (SFN_NDX(1) == 1)))
    return 0;

  /* figure out how many free entries we need, then find them; the file in
     entry 0 and, if it is a single entry and we have a dos file, the one in
     entry 1.  A deleted entry or a system file itself does not move, it is
     overwritten or freed */
  for (n = 0; (n < 2) && ((n == 0) || ((indices.vacate == 1) && (dname != NULL))); n++)
  {
    if ((ret = rootDirEntriesCount(opts, n)) < 0) return -1;
    count = (unsigned)ret;
    last = n + count - 1;
    if ((dir = cachedEntry(opts, last)) == NULL) return -1;
    if (!IS_DELETED(dir) && (*(dir->dir_name) != '\0') && (last != SFN_NDX(0)) &&
        ((dname == NULL) || (last != SFN_NDX(1))))
      indices.movecount[n] = count;
    indices.vacate = last + 1;
  }

  /* now find movecount free spots if > 1, if only 1 then we will just swap */
  if ((indices.movecount[0] == 1) && (indices.origsystemndx[0] >= indices.vacate))
  {
    indices.moveto[0] = indices.origsystemndx[0];  /* swap kernel with whatever in entry 0 */
  }
  /* dos filename entry to move, we are a single file, dos filename not already in place */
  if ((dname != NULL) && (indices.movecount[1] == 1) && (indices.origsystemndx[1] >= indices.vacate))
  {
    indices.moveto[1] = indices.origsystemndx[1]; /* swap dos with whatever in entry 1 */
  }
   
  /* find out new locations (after the entries we vacate) for any not swapped */
  if (indices.movecount[0] && !indices.moveto[0])
  {
    ndx = findFreeEntries(opts, indices.vacate, indices.movecount[0]);
    if (ndx == -2) return -1;
    if (ndx < 0) goto nospace;
    indices.moveto[0] = (unsigned)ndx;
  }
  if (indices.movecount[1] && !indices.moveto[1])
  {
    /* past the entries the 1st one is moved to, so they don't overlap */
    n = indices.vacate;
    if (indices.movecount[0] && (indices.moveto[0] != indices.origsystemndx[0]))
      n = indices.moveto[0] + indices.movecount[0];
    ndx = findFreeEntries(opts, n, indices.movecount[1]);
    if (ndx == -2) return -1;
    if (ndx < 0) goto nospace;
    indices.moveto[1] = (unsigned)ndx;
  }
  
  return 0;

nospace:
  printf("%s: not enough free root directory entries to put the system files first\n", pgm);
  return 1;
}

/* Does the moving of directory entries
   Kernel and optional DOS entries are in dos_system_entries already
   origsystemndx has the directory entries we are moving from and need to free
   tofreecount is how many entries to mark unused
   moveto is where the displaced entries are being moved to
   movecount is how many entries to move
   Returns 0 on success, -1 on a disk error. */
static int reorderRootDir(SYSOptions *opts)
{
  struct dirent *dir;
  unsigned stop = opts->rootDirSectors * ENTRIES_PER_SECT; /* max possible */
  unsigned i, n, nfiles;
  BOOL atend;

  if (indices.vacate == 0)
    return 0; /* already in place */
  nfiles = indices.tofreecount[1] ? 2 : 1; /* kernel and dos file, or kernel only */

  /* first we need to delete system entries, in case we are moving there (swapping) */
  for (n = 0; n < nfiles; n++)
    for (i = 0; i < indices.tofreecount[n]; i++)
      if (rootDirDelete(opts, indices.origsystemndx[n] + i) != 0) return -1;

  /* then actually move the entries out of the way */
  for (n = 0; n < 2; n++)
  {
    if (indices.movecount[n] == 0) continue;
    if (opts->verbose)
      printf("Moving root directory entries %u-%u to %u-%u\n", n, n + indices.movecount[n] - 1,
             indices.moveto[n], indices.moveto[n] + indices.movecount[n] - 1);
    /* moving past the end of directory? then mark new end after them */
    if ((dir = cachedEntry(opts, indices.moveto[n] + indices.movecount[n] - 1)) == NULL) return -1;
    atend = (*(dir->dir_name) == '\0');
    for (i = 0; i < indices.movecount[n]; i++)
      if (rootDirCopy(opts, indices.moveto[n] + i /*dstNdx*/, n + i /*srcNdx*/) != 0) return -1;
    if (atend && (indices.moveto[n] + indices.movecount[n] < stop))
    {
      if ((dir = cachedEntry(opts, indices.moveto[n] + indices.movecount[n])) == NULL) return -1;
      *(dir->dir_name) = '\0';
      dircache.dirty = TRUE;
    }
  }

  /* delete any extra entries we moved, 1st two are over written so don't matter */
  for (i = nfiles; i < indices.vacate; i++)
    if (rootDirDelete(opts, i) != 0) return -1;

  /* and finally save the system entries */
  if ((dir = cachedEntry(opts, 0)) == NULL) return -1;
  for (n = 0; n < nfiles; n++)
  {
    if (opts->verbose)
    {
      printf("Moving root directory entry %u to %u ", SFN_NDX(n), n);
      printFilename(system_file_entry[n].dir_name);
    }
    memcpy(dir + n, system_file_entry + n, DIRENT_SIZE);
  }
  dircache.dirty = TRUE;
  return cacheFlush(opts);
}

/* For FAT12/16 with an OEM (MS/PC-DOS style) boot sector the kernel and
   DOS files must be the first two root directory entries. */
#define NEED_DIR_UPDATE(o) (((o)->fs == FAT12 || (o)->fs == FAT16) && \
                            !(o)->kernel.stdbs && !(o)->altBSCode)

/* checks, before anything is written, that the root directory can be
   reordered; exits if not */
static void verifyRootDirFixupPossibleOrExit(SYSOptions *opts)
{
  UBYTE kname[FNAME_SIZE+FEXT_SIZE];
  UBYTE dname[FNAME_SIZE+FEXT_SIZE];
  BOOL hasdos = (opts->kernel.dos != NULL && *opts->kernel.dos);
  int ret;

  /* convert ASCIIZ 8.3 format to 83 space filled format same as dirent */
  setFilename(kname, opts->kernel.kernel);
  if (hasdos)
    setFilename(dname, opts->kernel.dos);

  dircache.sect = 0;
  dircache.dirty = FALSE;
  ret = verifyRootDirFixupPossible(opts, kname, hasdos ? dname : NULL);
  if (ret != 0)
  {
    if (ret < 0)
      printf("%s: error reading root directory\n", pgm);
    printf("Boot sector not written, root directory not changed.\n");
    exit(1);
  }
}

/* rearranges root directory so kernel & dos files are 1st two entries */
static void updateRootDir(SYSOptions *opts)
{
  if (opts->verbose)
    printf("Root directory: putting %s first\n", opts->kernel.kernel);
  if (reorderRootDir(opts) != 0)
  {
    printf("Error updating root directory, system files are not first!\n");
    exit(1);
  }
}
#endif


/* modify CHS information in boot sector to match existing values;
   mainly for hard drives so matches different BIOS settings
*/
void correct_bpb(FileSystem fs, unsigned drive, struct bootsectortype *oldboot, BOOL verbose)
{
  UBYTE default_bpb_buffer[0x5c];
  struct bootsectortype *default_bpb;
  char *valuesMsg = " boot sector values: % sectors/track: %u, heads: %u, hidden: %lu\n";

  /* bit 0 set if function to use current BPB, clear if Device
           BIOS Parameter Block field contains new default BPB
     bit 1 set if function to use track layout fields only
           must be clear if CL=60h
     bit 2 set if all sectors in track same size (should be set) (RBIL) */
  default_bpb_buffer[0] = 4;

  if (verbose)
    printf(valuesMsg, "Old", oldboot->bsSecPerTrack, oldboot->bsHeads, oldboot->bsHiddenSecs);

  /* don't change bpb for floppies, otherwise get default bpb (no changes on error) */
  if (drive < 2 || getDeviceParms(drive, fs, default_bpb_buffer) != 0)
      return;
  /* bpb returned beginning at byte 7 (+7), without the initial jump and and oemname field (-11) */
  default_bpb = (struct bootsectortype *)(default_bpb_buffer + 7 - 11);


  /* don't touch partitions (floppies most likely) that don't have hidden
     sectors */
  if (default_bpb->bsHiddenSecs == 0)
    return;

  oldboot->bsSecPerTrack = default_bpb->bsSecPerTrack;
  oldboot->bsHeads = default_bpb->bsHeads;
  oldboot->bsHiddenSecs = default_bpb->bsHiddenSecs;
  
  if (verbose)
    printf(valuesMsg, "Using default ", oldboot->bsSecPerTrack, oldboot->bsHeads, oldboot->bsHiddenSecs);
}


unsigned smallfat32;

/* determine filesystem from the BPB of boot sector bootsector, and where
   the root directory is (sets opts->rootSector and opts->rootDirSectors);
   exits if sector size or number of clusters is not supported */
static FileSystem get_fs_info(SYSOptions *opts, UBYTE *bootsector)
{
#ifdef WITHFAT32
  struct bootsectortype32 *bs32;
#endif
  struct bootsectortype *bs;
  FileSystem fs;

  /* alias bs structure to our sector buffer */
  bs = (struct bootsectortype *)bootsector;

  if (bs->bsBytesPerSec != SEC_SIZE)
  {
    printf("Sector size is not 512 but %u bytes - not currently supported!\n",
      bs->bsBytesPerSec);
    exit(1); /* Japan?! */
  }

  {
   /* see "FAT: General Overview of On-Disk Format" v1.02, 5.V.1999
    * (http://www.nondot.org/sabre/os/files/FileSystems/FatFormat.pdf)
    */
    ULONG fatSize, totalSectors, dataSectors, clusters;
#ifdef WITHFAT32
    bs32 = (struct bootsectortype32 *)bs;
    fatSize      = bs->bsFATsecs ? bs->bsFATsecs : bs32->bsBigFatSize;
#else
	fatSize      = bs->bsFATsecs;
#endif
    totalSectors = bs->bsSectors ? bs->bsSectors : bs->bsHugeSectors;
    opts->rootDirSectors = (bs->bsRootDirEnts * DIRENT_SIZE  /* 32 */
                 + bs->bsBytesPerSec - 1) / bs->bsBytesPerSec;

    /* 1st data sector, also root dir sector for FAT12/16, for FAT32 root dir = bsRootCluster-2+rootSector */
    opts->rootSector = bs->bsResSectors + (bs->bsFATs * fatSize);

    dataSectors = totalSectors - opts->rootSector - opts->rootDirSectors;
    clusters = dataSectors / (((bs->bsSecPerClust - 1) & 0xFF) + 1);

    if (bs->bsFATsecs == 0) {
      if (clusters >= 0xFFFfff5UL) {     /* FAT32 has 28 significant bits */
        printf("Too many clusters (%lXh) for FAT32 file system!\n", clusters);
        exit(1);
      }
      fs = FAT32;
      if (clusters < FAT_MAGIC16)
        smallfat32 = 1;
    } else {
      if (clusters < FAT_MAGIC)        /* < 4085 */
        fs = FAT12;
      else if (clusters < FAT_MAGIC16) /* < 65525 */
        fs = FAT16;
      else {
        printf("Too many clusters (%lXh) for non-FAT32 file system!\n", clusters);
        exit(1);
      }
    }
  }

  return fs;
}

/* the drive's current (old) boot sector, read once by read_old_bs */
static UBYTE oldBS[SEC_SIZE];
static BOOL oldBSRead = FALSE;

/* returns the drive's current (old) boot sector; only the first call reads
   it from the drive and determines filesystem and where the root directory
   is (opts->fs, opts->rootSector, opts->rootDirSectors).
   Note: get_old_bs updates the CHS portion of its BPB in place, and it is
   not read again after the new boot sector is written. */
static UBYTE *read_old_bs(SYSOptions *opts)
{
  if (!oldBSRead)
  {
    if (opts->verbose)
    {
      printf("Reading current bootsector from drive %c:\n", opts->dstDrive + 'A');
    }

    /* get current boot sector */
    readDriveBS(opts->dstDrive, oldBS);
    oldBSRead = TRUE;

    /* determine filesystem and where root directory is */
    opts->fs = get_fs_info(opts, oldBS);
  }
  return oldBS;
}

/* reads in current (old) boot sector, determine filesystem, and update CHS portion of BPB */
UBYTE *get_old_bs(SYSOptions *opts)
{
  UBYTE *oldboot = read_old_bs(opts);

  /* backup original boot sector when requested */
  if (opts->bsFileOrig)
  {
    printf("Backing up current boot sector to %s\n", opts->bsFileOrig);
    saveBS(opts->bsFileOrig, oldboot);
  }

  correct_bpb(opts->fs, opts->dstDrive, (struct bootsectortype *)oldboot, opts->verbose);


  return oldboot;
}

#if defined(WITHOEMCOMPATBS) && defined(RELOCATECLUSTERS)

/* FAT12/16 cluster relocation

   MS-DOS and PC-DOS 3.x and 4 loaders expect the kernel (BIOS) file's
   data to begin at cluster 2, the start of the data area; this places the
   start of the file there when it is elsewhere.  It works on whole clusters
   through the FAT (as FAT is cluster based and not sector based, this 
   simplifies it some).  A few disks that moving by single sectors could fix
   will warn (and not boot), but the system is still transferred.
   We skip relocating on later kernels as an error during cluster moving
   could cause corruption and no longer needed, but will work if done.
   
   The MSLOAD protocol needs the 1st 3 (or 4 on later kernels) sectors
   to be contiguous and for versions before 5 must begin at cluster 2.
   We relocate 4 clusters so regardless of cluster size at least 4 sectors
   in a row begin at cluster 2.
 */
#define RELOC_CLUSTERS 4

static struct {
  ULONG fatStart;               /* sector of the 1st FAT */
  ULONG fatSecs;                /* sectors per FAT */
  ULONG dataStart;              /* sector of cluster 2 */
  unsigned nfats;               /* FAT copies, all are updated */
  unsigned spc;                 /* sectors per cluster */
  unsigned maxClus;             /* highest cluster number */
  unsigned bad;                 /* bad cluster mark, 0xFF7 or 0xFFF7 (and up = end of chain) */
} fatinfo;

#define CLUSTER_SECTOR(c) (fatinfo.dataStart + (ULONG)((c) - 2) * fatinfo.spc)

/* one sector FAT cache, written back to every FAT copy */
static struct {
  BYTE buf[SEC_SIZE];
  ULONG sect;                   /* sector within the FAT, valid if valid */
  BOOL valid;
  BOOL dirty;
} fatcache;

/* Writes the cached FAT sector to every FAT copy, if it was changed.
   Returns 0, or -1 on a disk error.
 */
static int fatFlush(SYSOptions *opts)
{
  unsigned n;
  if (fatcache.valid && fatcache.dirty)
  {
    for (n = 0; n < fatinfo.nfats; n++)
      if (MyAbsReadWrite(opts->dstDrive, 1, fatinfo.fatStart + n * fatinfo.fatSecs + fatcache.sect,
                         fatcache.buf, 1) != 0)
        return -1;
    fatcache.dirty = FALSE;
  }
  return 0;
}

/* Loads 1 sector of the 1st FAT which contains offset byte into
   the sector cache (flushing any pending updates, dirty fatcache).
   Returns a pointer into the cache of FAT offset byte, or NULL on a disk error.
 */
static UBYTE *fatByte(SYSOptions *opts, ULONG offset)
{
  ULONG sect = offset / SEC_SIZE;
  if (!fatcache.valid || sect != fatcache.sect)
  {
    if ((fatFlush(opts) != 0) ||
        (MyAbsReadWrite(opts->dstDrive, 1, fatinfo.fatStart + sect, fatcache.buf, 0) != 0))
    {
      fatcache.valid = FALSE;
      return NULL;
    }
    fatcache.sect = sect;
    fatcache.valid = TRUE;
  }
  return (UBYTE *)fatcache.buf + (unsigned)(offset % SEC_SIZE);
}

/* calculates appropriate byte offset in FAT for given FAT12 or FAT16 cluster entry */
#define FAT_OFFSET(opts, c) (((opts)->fs == FAT16) ? (ULONG)(c) * 2 : (ULONG)(c) + (c) / 2)

/* Reads the FAT12 or FAT16 entry of cluster clus.
   Stores it in *val; returns 0, or -1 on a disk error.
 */
static int fatGet(SYSOptions *opts, unsigned clus, unsigned *val)
{
  UBYTE *p;
  unsigned v;
  ULONG off = FAT_OFFSET(opts, clus);

  /* get 12 or 16 bits packed in 2 bytes, fetched separately as FAT12
     entries can span sectors since only 1.5 bytes (FAT16 always fit
     in same sector since sector size evenly divisible by 2) */
  if ((p = fatByte(opts, off)) == NULL)
    return -1;
  v = *p; /* low byte of FAT entry */
  if ((p = fatByte(opts, off + 1)) == NULL)
    return -1;
  v |= (unsigned)*p << 8; /* high byte of FAT entry */
  /* even FAT12 clusters are the low 12 bits of the word,
     odd ones the high 12 bits */
  if (opts->fs == FAT12)
    v = (clus & 1) ? (v >> 4) : (v & 0xFFF);
  *val = v;
  return 0;
}

/* Changes the FAT12 or FAT16 entry of cluster clus to val
   (in the cache, written to every FAT copy by fatFlush).
   Returns 0, or -1 on a disk error.
 */
static int fatSet(SYSOptions *opts, unsigned clus, unsigned val)
{
  UBYTE *p;
  ULONG off = FAT_OFFSET(opts, clus);

  /* for FAT12 we need to set proper 12 bits of 2 bytes,
     if odd entry then low nibble is shared with previous entry
     or even entry then high nibble is shared with next entry */
  if ((p = fatByte(opts, off)) == NULL)
    return -1;
  if ((opts->fs == FAT12) && (clus & 1))
    *p = (UBYTE)((*p & 0x0F) | ((val & 0x0F) << 4));
  else
    *p = (UBYTE)val;
  /* we updated this sector, in case of FAT12 next byte could
     be in next sector, so mark dirty so saved before loading
     next sector in our cache */
  fatcache.dirty = TRUE;

  /* get second byte, for FAT16 high 8 bits, for FAT12 if odd
     entry then high 8 bits and if even entry high 4 bits */
  if ((p = fatByte(opts, off + 1)) == NULL)
    return -1;
  if (opts->fs == FAT16)
    *p = (UBYTE)(val >> 8);
  else if (clus & 1)
    *p = (UBYTE)(val >> 4);
  else
    *p = (UBYTE)((*p & 0xF0) | ((val >> 8) & 0x0F));
  fatcache.dirty = TRUE;
  return 0;
}

/* Finds the first free cluster at or after start'ing cluster.
   Returns it, 0 if there is none, or -1 on a disk error.
 */
static long findFreeCluster(SYSOptions *opts, unsigned start)
{
  unsigned c, val;
  for (c = start; c <= fatinfo.maxClus; c++)
  {
    if (fatGet(opts, c, &val) != 0)
      return -1;
    if (val == 0) /* found a free cluster */
      return (long)c;
  }
  /* sorry, no vacancies */
  return 0;
}

/* Finds the cluster whose FAT entry links to clus, which
   is what must be relinked when clus moves.
   Returns it, 0 if none (clus starts a chain), or -1 on a disk error.
 */
static long findPrevCluster(SYSOptions *opts, unsigned clus)
{
  unsigned c, val;
  for (c = 2; c <= fatinfo.maxClus; c++)
  {
    if (fatGet(opts, c, &val) != 0)
      return -1;
    if (val == clus) /* next cluster in chain matches, we found it */
      return (long)c;
  }
  /* no previous cluster, either unused or start of chain */
  return 0;
}

/* Finds the root directory entry (file or directory) whose
   chain starts at clus, which we need to update if we move
   its first cluster (start of the FAT chain).
   Note we do not support moving if cluster data is for a
   file or directory not in the root directory 
   (i.e. a file or directory in a subdirectory)!
   Returns its index, -1 if none, or -2 on a disk error.
 */
static long rootFindStart(SYSOptions *opts, unsigned clus)
{
  struct dirent *dir;
  unsigned i;
  unsigned stop = opts->rootDirSectors * ENTRIES_PER_SECT;
  for (i = 0; i < stop; i++)
  {
    if ((dir = cachedEntry(opts, i)) == NULL)
      return -2;
    if (*(dir->dir_name) == '\0')
      break;
    if (IS_DELETED(dir) || IS_VOLUME_LABEL(dir))   /* also LFN parts */
      continue;
    if (dir->dir_start == clus)
      return (long)i;
  }
  return -1;
}

/* Copies the data of cluster "from" to cluster "to", as many
   sectors at a time as fit in copy.c's static copybuffer.
   Returns 0, or -1 on a disk error.
 */
static int copyCluster(SYSOptions *opts, unsigned from, unsigned to)
{
  unsigned s, n;
  for (s = 0; s < fatinfo.spc; s += n)
  {
    n = fatinfo.spc - s;
    if (n > COPY_SIZE / SEC_SIZE)
      n = COPY_SIZE / SEC_SIZE;
    if ((MyAbsReadWrite(opts->dstDrive, n, CLUSTER_SECTOR(from) + s, copybuffer, 0) != 0) ||
        (MyAbsReadWrite(opts->dstDrive, n, CLUSTER_SECTOR(to) + s, copybuffer, 1) != 0))
      return -1;
  }
  return 0;
}

/* After a directory's 1st cluster is moved to clus, correct the
   cluster index for its self "." entry and the parent ".." entry
   of each subdirectory it contains.
   Returns 0, or -1 on a disk error.
 */
static int fixDirLinks(SYSOptions *opts, unsigned clus)
{
  struct dirent *dir;
  struct dirent *sub = (struct dirent *)(copybuffer + SEC_SIZE);
  unsigned c = clus, s, i, val;

  /* "." is the 1st entry of the directory */
  if (MyAbsReadWrite(opts->dstDrive, 1, CLUSTER_SECTOR(clus), copybuffer, 0) != 0)
    return -1;
  /* correct its starting cluster index */
  ((struct dirent *)copybuffer)->dir_start = (UWORD)clus;
  /* and save the updated directory entry to disk */
  if (MyAbsReadWrite(opts->dstDrive, 1, CLUSTER_SECTOR(clus), copybuffer, 1) != 0)
    return -1;

  /* ".." is the 2nd entry of each subdirectory */
  for (val = clus; ((val >= 2) && (val < fatinfo.bad)); c = val)
  {
    /* read all the sectors in cluster this directory entry references */
    for (s = 0; s < fatinfo.spc; s++)
    {
      if (MyAbsReadWrite(opts->dstDrive, 1, CLUSTER_SECTOR(c) + s, copybuffer, 0) != 0)
        return -1;
      /* for each sector, cycle through each directory entry */
      for (i = 0; i < ENTRIES_PER_SECT; i++)
      {
        dir = (struct dirent *)copybuffer + i;
        if (*(dir->dir_name) == '\0')
          return 0; /* end of directory */
        if (IS_DELETED(dir) || IS_VOLUME_LABEL(dir) || (*(dir->dir_name) == '.') ||
            !(dir->dir_attrib & D_DIR) || (dir->dir_start < 2))
          continue;
          
        /* it is a subdirectory, we need to fixup its parent pointer
           the directory we moved has an entry which tells us where the subdirectory data
           starts, so we need to read its 1st sector and set its 2nd entry (the ..) to
           update its parent pointer to where our directory now starts at.
         */
        if (MyAbsReadWrite(opts->dstDrive, 1, CLUSTER_SECTOR(dir->dir_start), sub, 0) != 0)
          return -1;
        sub[1].dir_start = (UWORD)clus;
        if (MyAbsReadWrite(opts->dstDrive, 1, CLUSTER_SECTOR(dir->dir_start), sub, 1) != 0)
          return -1;
      }
    }
    
    /* get next cluster in directory's chain */
    if (fatGet(opts, c, &val) != 0)
      return -1;
  }
  return 0; /* end of chain */
}

/* Moves cluster "from" to the free cluster "to"
   We copy the data, gives "to" "from"'s FAT entry, links "to" in place of "from"
   (in the previous cluster's FAT entry, or the root directory entry when "from"
   starts a chain), then frees "from".  Each step is written before the next,
   so stopping anywhere at worst leaves a lost cluster.
   We do not support moving clusters for files or subdirectories not in root dir.
   Returns 0 if moved, 1 if from starts the chain of a file outside the root
   directory (not moved), or -1 on a disk error.
 */
static int moveCluster(SYSOptions *opts, unsigned from, unsigned to)
{
  struct dirent *dir;
  long prev, ndx = -1;
  unsigned next;
  BOOL isdir = FALSE;

  if ((prev = findPrevCluster(opts, from)) < 0)
    return -1;
  /* are we at the start of a chain? */
  if (prev == 0)
  {
    if ((ndx = rootFindStart(opts, from)) == -2)
      return -1;
    if (ndx < 0)
      return 1; /* chain of a file in a subdirectory (or lost) */
  }

  if (opts->verbose)
    printf("Moving cluster %u to %u\n", from, to);

  if ((copyCluster(opts, from, to) != 0) || (fatGet(opts, from, &next) != 0) ||
      (fatSet(opts, to, next) != 0))
    return -1;
  if (prev) /* update chain with new cluster */
  {
    if (fatSet(opts, (unsigned)prev, to) != 0)
      return -1;
  }
  else /* we need to fixup directory entries */
  {
    if ((dir = cachedEntry(opts, (unsigned)ndx)) == NULL)
      return -1;
    dir->dir_start = (UWORD)to;
    isdir = (dir->dir_attrib & D_DIR) ? TRUE : FALSE;
    dircache.dirty = TRUE;
    /* FAT entry of to before the entry pointing at it, so stopping anywhere
       at worst loses a cluster, never cross-links one */
    if ((fatFlush(opts) != 0) || (cacheFlush(opts) != 0) ||
        (isdir && (fixDirLinks(opts, to) != 0)))
      return -1;
  }
  /* mark cluster we moved from as free so we can use it later */
  if (fatSet(opts, from, 0) != 0)
    return -1;
  return ((fatFlush(opts) != 0) || (cacheFlush(opts) != 0)) ? -1 : 0;
}

/* Makes initial RELOC_CLUSTERS count of data clusters beginning at
   first cluster (cluster 2) free (unused) clusters.  
   We first check if there are enough free clusters and no bad
   clusters before moving any data to a different cluster.
   We only move to free clusters, so on a full disk we will fail early.
   We do not support moving data clusters for files or subdirectories
   not in the root directory (gain not worth recursion code bloat), 
   i.e. a used cluster whose chain does not start in a root directory entry.
   Returns 0 if done, 1 if not possible, or -1 on a disk error.
 */
static int freeStartClusters(SYSOptions *opts)
{
  unsigned c, n, val;
  long f;
  int ret;

  /* sanity check */
  if (fatinfo.maxClus < 2 + RELOC_CLUSTERS)
    return 1;
    
  /* for each cluster to move, make sure enough free clusters available, need not be contiguous */
  for (c = 2 + RELOC_CLUSTERS, n = 0; n < RELOC_CLUSTERS; n++, c = (unsigned)f + 1)
  {
    if ((f = findFreeCluster(opts, c)) < 0)
      return -1;
    if (f == 0)
      return 1; /* not enough free clusters */
    /* f is the first free cluster at or after c, next search starts after it */
  }
  
  /* validate we can move the clusters, not bad sectors and not data in a subdirectory somewhere */
  for (c = 2; c < 2 + RELOC_CLUSTERS; c++)
  {
    if (fatGet(opts, c, &val) != 0)
      return -1;
    if (val == 0) /* unused, already free! */
      continue;
    if (val == fatinfo.bad) /* time to get a new disk */
      return 1;
    if ((f = findPrevCluster(opts, c)) < 0)
      return -1;
    if ((f == 0) && ((f = rootFindStart(opts, c)) < 0))
      return (f == -2) ? -1 : 1;
  }

  /* and now we are actually moving data */
  for (c = 2; c < 2 + RELOC_CLUSTERS; c++)
  {
    if (fatGet(opts, c, &val) != 0)
      return -1;
    if (val == 0) /* nothing to move */
      continue;
    if ((f = findFreeCluster(opts, 2 + RELOC_CLUSTERS)) <= 0)
      return -1; /* checked above */
    if ((ret = moveCluster(opts, c, (unsigned)f)) != 0)
      return (ret < 0) ? -1 : 1;
  }
  
  /* if we made it here, then we have RELOC_CLUSTERS available at start of disk */
  return 0;
}

/* Meat & Potatoes of this work.  Ensure the kernel file's 1st RELOC_CLUSTERS
   (or the whole file if smaller) are contiguous on disk beginning at cluster 2.
   Note that there is no cluster 0 and 1, cluster 2 is first data cluster.
   Returns 0 if done or not needed, 1 if not possible, or -1 on a disk error.
 */
static int relocateKernel(SYSOptions *opts, const UBYTE *kname)
{
  struct dirent *dir;
  unsigned sfnNdx, lfnNdx, i, n, c, val;
  int ret;

  /* get our kernel's directory entry so we know where it is on disk */
  if ((ret = rootDirEntry(opts, 0, kname, &sfnNdx, &lfnNdx, NULL)) != 0)
    return (ret == -1) ? 1 : -1;

  if ((dir = cachedEntry(opts, sfnNdx)) == NULL)
    return -1;
    
  /* c is the the starting cluster of the kernel, when done should == 2 */
  c = dir->dir_start;
  if (c < 2)
    return 1; /* empty file */

  /* Warning! moving cluster data has a small inherent risk if machine crashes
     or powered off at wrong time or disk read/write error happens, so we
     limit this to the known DOS versions that need it.
     Only MS/PC DOS 3.x and 4 loaders need the file at cluster 2.
     For MS/PC DOS 4+, the MSLOAD begins with a near or short jmp,
     then version byte >= 4 or for later Windows 9x kernels the file is
     a MX EXE instead of binary SYS file.  So check if version 5+ and skip.
     Note that this check can be bypassed, later kernels will boot fine if
     relocated, it is just not needed anymore as they use start cluster
     in the directory entry instead of assuming cluster 2.
     We only move up to the first RELOC_CLUSTERS (4) clusters.
   */
   
  /* read first sector of kernel file */
  if (MyAbsReadWrite(opts->dstDrive, 1, CLUSTER_SECTOR(c), copybuffer, 0) != 0)
    return -1;
  /* check if MZ EXE or version field >= 5 and if so, then nothing need be done */
  if (((copybuffer[0] == 'M') && (copybuffer[1] == 'Z')) ||
      ((((UBYTE)copybuffer[0] == 0xE9) || ((UBYTE)copybuffer[0] == 0xEB)) &&
       ((UBYTE)copybuffer[3] >= 5)))
    return 0;

  /* follow chain and see if already in place? */
  for (i = 0; i < RELOC_CLUSTERS; i++)
  {
    if (c != 2 + i)
      break;
    if (fatGet(opts, c, &val) != 0)
      return -1;
    if ((val < 2) || (val >= fatinfo.bad))
      i = RELOC_CLUSTERS - 1; /* file ends here */
    c = val;
  }
  if (i == RELOC_CLUSTERS)
    return 0;  /* initial clusters good to go */

  /* lets make some space for our kernel at the beginning of the disk */
  if ((ret = freeStartClusters(opts)) != 0)
    return ret;

  /* move the kernel's i-th cluster to cluster 2+i (now free)
     We do this in multiple passes, moving 1 cluster at time
     A chain shorter than i means the whole file is placed, so we are done;
     a cluster already at 2+i is left alone; otherwise moveCluster copies it
     to 2+i and relinks the chain (or the directory entry) to it. 
   */
  for (i = 0; i < RELOC_CLUSTERS; i++)
  {
    /* re-fetch as moveCluster's directory writes may reuse the cache */
    if ((dir = cachedEntry(opts, sfnNdx)) == NULL)
      return -1;
    c = dir->dir_start;
    for (n = 0; n < i; n++)
    {
      if (fatGet(opts, c, &val) != 0)
        return -1;
      if ((val < 2) || (val >= fatinfo.bad))
        return 0; /* file has fewer clusters */
      c = val;
    }
    if (c == 2 + i)
      continue;
    if ((ret = moveCluster(opts, c, 2 + i)) != 0)
      return (ret < 0) ? -1 : 1;
  }
  return 0;
}

/* Sets up the FAT geometry to ensure our sector offsets properly 
   translate from the boot sector, then relocates the kernel file
   with the drive locked.  If not possible to do the move then only
   warns, since the files are copied and SYS otherwise succeeded.
   On any disk error exit with error message.
 */
static void relocateKernelFile(SYSOptions *opts)
{
  struct bootsectortype *bs = (struct bootsectortype *)read_old_bs(opts);
  UBYTE kname[FNAME_SIZE+FEXT_SIZE];
  ULONG total;
  int ret;

  fatinfo.fatStart = bs->bsResSectors;
  fatinfo.fatSecs = bs->bsFATsecs;
  fatinfo.nfats = bs->bsFATs;
  fatinfo.spc = bs->bsSecPerClust;
  fatinfo.dataStart = opts->rootSector + opts->rootDirSectors;
  total = bs->bsSectors ? bs->bsSectors : bs->bsHugeSectors;
  fatinfo.maxClus = (unsigned)((total - fatinfo.dataStart) / fatinfo.spc + 1);
  fatinfo.bad = (opts->fs == FAT16) ? 0xFFF7 : 0xFF7;
  fatcache.valid = fatcache.dirty = FALSE;
  dircache.sect = 0;
  dircache.dirty = FALSE;

  setFilename(kname, opts->kernel.kernel);
  lockDrive(opts->dstDrive);  /* also makes DOS drop its buffers of the drive */
  ret = relocateKernel(opts, kname);
  unLockDrive(opts->dstDrive);
  if (ret < 0)
  {
    printf("%s: error moving clusters of %s!\n", pgm, opts->kernel.kernel);
    exit(1);
  }
  if (ret > 0)
    printf("%s: warning, can't move system file to beginning of partition\n", pgm);
}

#endif /* WITHOEMCOMPATBS && RELOCATECLUSTERS */

/* copies appropriate boot code into newboot based on file system and options,
   determines if chs, lba, or both are used
*/
void get_new_bs(SYSOptions *opts, UBYTE newboot[])
{
  register FileSystem fs = opts->fs;
  if (fs == FAT32)
  {
	if (opts->verbose)
		printf("FAT type: FAT32%s\n", smallfat32 ? " (small)" : "");

#ifdef WITHFAT32                /* copy one of the FAT32 boot sectors */
    if (!opts->kernel.stdbs)    /* MS/PC DOS compatible BS requested */
    {
      printf("%s: FAT32 versions of PC/MS DOS compatible boot sectors\n"
             "are not supported.\n", pgm);
      exit(1);
    }

    /* user may force explicity lba or chs, otherwise base on if LBA available */
    if ((opts->force==LBA) || ((opts->force==AUTO) && haveLBA()))
      memcpy(newboot, fat32lba, SEC_SIZE);
    else /* either auto mode & no LBA detected or forced CHS */
      memcpy(newboot, fat32chs, SEC_SIZE);
#else
    printf("SYS hasn't been compiled with FAT32 support.\n"
           "Consider using -DWITHFAT32 option.\n");
    exit(1);
#endif
  }
  else
  { /* copy the FAT12/16 CHS+LBA boot sector */
	if (opts->verbose)
		printf("FAT type: FAT1%c\n", fs + '0' - 10);

    if (opts->kernel.stdbs)
    {
      /* copy over appropriate boot sector, FAT12 or FAT16 */
      memcpy(newboot, (fs == FAT16) ? fat16com : fat12com, SEC_SIZE);

      /* !!! if boot sector changes then update these locations !!! */
      {
          /* magic offset: LBA detection */
          unsigned offset;
          offset = (fs == FAT16) ? 0x178 : 0x17B;
          
          if ( (newboot[offset]==0x84) && (newboot[offset+1]==0xD2) ) /* test dl,dl */
          {
            /* if always use LBA then NOP out conditional jmp over LBA logic if A: */
            if (opts->force==LBA)
            {
                offset+=2;  /* jz */
                newboot[offset] = 0x90;  /* NOP */  ++offset;
                newboot[offset] = 0x90;  /* NOP */
            }
            else if (opts->force==CHS) /* if force CHS then always skip LBA logic */
            {
                newboot[offset] = 0x30;  /* XOR */
            }
          }
          else
          {
            printf("%s: Internal error: FAT1%c LBA detect unexpected content\n",
        	pgm, fs == FAT12 ? '2' : '6');
            exit(1);
          }
      }
    }
    else
    {
#ifdef WITHOEMCOMPATBS
      printf("Using OEM (PC/MS-DOS) compatible boot sector.\n");
      memcpy(newboot, (fs == FAT16) ? oemfat16 : oemfat12, SEC_SIZE);
#else
      printf("Internal Error: no OEM compatible boot sector!\n");
#endif
    }
  }
}


/* Copy disk parameter from old sector to new sector */
void copy_disk_parameters(FileSystem fs, UBYTE oldboot[], UBYTE newboot[])
{
#ifdef WITHFAT32
  if (fs == FAT32)
    memcpy(&newboot[SBOFFSET], &oldboot[SBOFFSET], SBSIZE32);
  else
#endif
    memcpy(&newboot[SBOFFSET], &oldboot[SBOFFSET], SBSIZE);
}


/* based on user options, patch portions of boot sector */
void patch_bs(SYSOptions *opts, UBYTE newboot[])
{
  int bsBiosMovOff;  /* offset in bs to mov [drive],dl that we NOP out */
  struct bootsectortype *bs = (struct bootsectortype *)newboot;

#ifdef WITHFAT32
  struct bootsectortype32 *bs32;

  if (opts->fs == FAT32)
  {
    bs32 = (struct bootsectortype32 *)newboot;
    /* ensure appears valid, if not then force valid */
    if ((bs32->bsBackupBoot < 1) || (bs32->bsBackupBoot > bs32->bsResSectors))
    {
      if (opts->verbose)
        printf("BPB appears to have invalid backup boot sector #, forcing to default.\n");
      bs32->bsBackupBoot = 0x6; /* ensure set, 6 is MS defined bs size */
    }
    bs32->bsDriveNumber = opts->defBootDrive;

    /* the location of the "0060" segment portion of the far pointer
       in the boot sector is just before cont: in boot*.asm.
       This happens to be offset 0x78 for FAT32 and offset 0x5c for FAT16 

       force use of value stored in bs by NOPping out mov [drive], dl
       0x82: 88h,56h,40h for fat32 chs & lba boot sectors

       i.e. BE CAREFUL WHEN YOU CHANGE THE BOOT SECTORS !!! 
    */
    if (opts->kernel.stdbs)
    {
      /* magic offset: loadsegoff_60 */
      int defaultload = *(UWORD *)(&newboot[0x78]);
      if (defaultload != 0x60 && defaultload != 0x70) {
        printf("%s: Internal error: FAT32 load seg unexpected content\n", pgm);
        exit(1);
      }
      *(UWORD *)(&newboot[0x78]) = opts->kernel.loadaddr;
      bsBiosMovOff = 0x82;	/* magic offset: mov byte [bp + 40h], dl */
    }
    else /* compatible bs */
    {
      printf("%s: INTERNAL ERROR: how did you get here?\n", pgm);
      exit(1);
    }

#ifdef DEBUG
    printf(" FAT starts at sector %lx + %x\n",
           bs32->bsHiddenSecs, bs32->bsResSectors);
#endif
  }
  else
#endif
  {

    /* establish default BIOS drive # set in boot sector */
    bs->bsDriveNumber = opts->defBootDrive;

    /* the location of the "0060" segment portion of the far pointer
       in the boot sector is just before cont: in boot*.asm.
       This happens to be offset 0x78 for FAT32 and offset 0x5c for FAT16 
       The oem boot sectors do not have/need this value for patching.

       the location of the jmp address (patching from
       EA00007000 [jmp 0x0070:0000] to EA00207000 [jmp 0x0070:0200])
       0x11A: for fat12 oem boot sector
       0x118: for fat16 oem boot sector
       The standard boot sectors do not have/need this value patched.

       force use of value stored in bs by NOPping out mov [drive], dl
       0x66: 88h,56h,24h for fat16 and fat12 boot sectors
       0x4F: 88h,56h,24h for oem compatible fat16 and fat12 boot sectors
       
       i.e. BE CAREFUL WHEN YOU CHANGE THE BOOT SECTORS !!! 
    */
    if (opts->kernel.stdbs)
    {
      /* magic offset: loadsegoff_60 */
      int defaultload = *(UWORD *)(&newboot[0x5C]);
      if (defaultload != 0x60 && defaultload != 0x70) {
        printf("%s: Internal error: FAT1%c load seg unexpected content\n",
        	pgm, opts->fs == FAT12 ? '2' : '6');
        exit(1);
      }
      /* this sets the segment we load the kernel to, default is 0x60:0 */
      *(UWORD *)(&newboot[0x5C]) = opts->kernel.loadaddr;
      bsBiosMovOff = 0x66;	/* magic offset: mov byte [bp + 24h], dl */
    }
    else
    {
      int defaultload;
      /* load segment hard coded to 0x70 in oem compatible boot sector, */
      /* this however changes the offset jumped to default 0x70:0       */
      if (opts->fs == FAT12) {
        /* magic offset: jmp LOADSEG:xxxxh */
        defaultload = *(UWORD *)(&newboot[0x11A]);
        *(UWORD *)(&newboot[0x11A]) = opts->kernel.loadaddr;
      } else {
        /* magic offset: jmp LOADSEG:xxxxh */
        defaultload = *(UWORD *)(&newboot[0x118]);
        *(UWORD *)(&newboot[0x118]) = opts->kernel.loadaddr;
      }
      if (defaultload != 0x0 && defaultload != 0x200) {
        printf("%s: Internal error: OEM FAT1%c load ofs unexpected content\n",
        	pgm, opts->fs == FAT12 ? '2' : '6');
        exit(1);
      }
      bsBiosMovOff = 0x4F;	/* magic offset: mov byte [bp + 24h], dl */

      /* RxDOS's RXDOSBIO.SYS always uses 32 bit sector count, so ensure we
         duplicate 16 bit sector count instead of leaving 32 bit value as 0 */
      if (bs->bsSectors && stricmp(opts->kernel.kernel, "RXDOSBIO.SYS") == 0)
        bs->bsHugeSectors = bs->bsSectors;
    }
  }

  if ( (newboot[bsBiosMovOff]==0x88) && (newboot[bsBiosMovOff+1]==0x56) )
  {
    if (opts->ignoreBIOS)
    {
      newboot[bsBiosMovOff] = 0x90;  /* NOP */  ++bsBiosMovOff;
      newboot[bsBiosMovOff] = 0x90;  /* NOP */  ++bsBiosMovOff;
      newboot[bsBiosMovOff] = 0x90;  /* NOP */  ++bsBiosMovOff;
    }
  }
  else
  {
    printf("%s: Internal error: Unit save unexpected content\n", pgm);
    exit(1);
  }

  /* originally OemName was "FreeDOS", changed for better compatibility */
  memcpy(bs->OemName, "FRDOS5.1", 8); /* Win9x seems to require
                                         5 uppercase letters,
                                         digit(4 or 5) dot digit */

  /* set filename of kernel (file) to load */
  /* magic offset: (first) kernel filename */
  setFilename(&newboot[0x1f1], opts->kernel.kernel);

  if (opts->verbose)
  {
    /* there's a zero past the kernel name in all boot sectors */
    printf("Boot sector kernel name set to %s\n", &newboot[0x1f1]);
    if (opts->kernel.stdbs)
      printf("Boot sector kernel load segment set to %X:0h\n", opts->kernel.loadaddr);
    else
      printf("Boot sector kernel jmp address set to 70:%Xh\n", opts->kernel.loadaddr);
  }
}



/* write drive's boot record unmodified to bsFile */
void dumpBS(SYSOptions *opts)
{
  UBYTE bootsector[SEC_SIZE];

  /* load boot code for drive */
  readDriveBS(opts->dstDrive, bootsector);

  /* write out boot code to file */
  saveBS(opts->altBSCode, bootsector);
  
  printf("Boot sector retrieved.\n");
}


/* prepare boot sector and write it to drive's boot record */
static UBYTE* storeBS(SYSOptions *opts, int updateBPB)
{
  static UBYTE newboot[SEC_SIZE];
  UBYTE *oldboot;
  
  /* read existing boot sector to get BPB from previously formatted volume,
     also sets opts->fs */
  oldboot = get_old_bs(opts);

  /* load new boot code via external file or from compiled in resource */
  if (opts->altBSCode)
  {
    /* load boot code from file */
    readBS(opts->altBSCode, newboot);
  } 
  else
  {
    /* determine which built-in boot code to install based on kernel and other options */
    get_new_bs(opts, newboot);
  }

  if (updateBPB)
  {
    /* copy over BPB information so we can write it back again */
    copy_disk_parameters(opts->fs, oldboot, newboot);
  }

  if (!opts->altBSCode)
  {
    /* update boot sector based on options selected */
    patch_bs(opts, newboot);
  }

  if (opts->writeBS)
  {
    if (opts->verbose)
      printf("Writing new bootsector to drive %c:\n", opts->dstDrive + 'A');

    /* write newboot to a drive */
    saveDriveBS(opts->dstDrive, newboot);
    if (!opts->skipBakBSCopy)
        saveDriveBackupBS(opts, newboot);
   
  } /* if write boot sector to boot record*/

  if (opts->bsFile != NULL)
  {
    if (opts->verbose)
      printf("Writing new bootsector to file %s\n", opts->bsFile);

    saveBS(opts->bsFile, newboot);
  } /* if write boot sector to file*/

  return newboot;
}

/* write bs in bsFile to drive's boot record unmodified */
void restoreBS(SYSOptions *opts)
{
  storeBS(opts, 0);
  printf("Boot sector restored.\n");
}

/* write bs in bsFile to drive's boot record updating BPB */
void putBS(SYSOptions *opts)
{
  storeBS(opts, 1);
  printf("Finished putting boot sector.\n");
}

/* determines correct boot sector, patches, backup, and write new boot sector */
void put_boot(SYSOptions *opts)
{
  UBYTE *newboot;
#ifdef WITHOEMCOMPATBS
  /* determine filesystem and where the root directory is, needed by the check
     below (read once, storeBS uses the same old boot sector) */
  read_old_bs(opts);

  /* the root directory is changed after the boot sector is written, 
     but before writing verify should be possible to reorder entries if needed */
  if (NEED_DIR_UPDATE(opts))
  {
    verifyRootDirFixupPossibleOrExit(opts);
  }
#endif
  
  newboot = storeBS(opts, 1);

  if (opts->verbose) /* display information about filesystem */
  {
    struct bootsectortype *bs;
    bs = (struct bootsectortype *)newboot;
    printf("Root dir entries = %u\n", bs->bsRootDirEnts);

    printf("FAT starts at sector (%lu + %u)\n",
           bs->bsHiddenSecs, bs->bsResSectors);
    printf("Root directory starts at sector (PREVIOUS + %u * %u)\n",
           bs->bsFATsecs, bs->bsFATs);
  }
  
#ifdef WITHOEMCOMPATBS
  /* if OEM and FAT12/16 then update root directory so system files 1st two entries */
  if (NEED_DIR_UPDATE(opts))
  {
    updateRootDir(opts);
#ifdef RELOCATECLUSTERS
    /* older MS and PC DOS versions don't use dir entry, but assume cluster 2 */
    relocateKernelFile(opts);
#endif /* RELOCATECLUSTERS */
  }
#endif /* WITHOEMCOMPATBS */

} /* put_boot */
