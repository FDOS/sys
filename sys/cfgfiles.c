/***************************************************************

                                  cfgfiles.c
                                    DOS-C

                            sys utility for DOS-C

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

/* default CONFIG.SYS contents */
static CONST char defaultConfigSys[] =
  "FILES=20\r\n";


/* TRUE if drive:\filename exists, FALSE if not or filename is NULL */
static BOOL fileExists(COUNT drive, CONST char *filename)
{
  char path[SYS_MAXPATH];
  struct stat fstatbuf;

  if (filename == NULL)
    return FALSE;
  sprintf(path, "%c:\\%s", 'A' + drive, filename);
  return stat(path, &fstatbuf) == 0;
}

/* create drive:\filename and write text to it
   returns TRUE if successfully created file or FALSE on error
 */
static BOOL writeTextFile(COUNT drive, CONST char *filename, CONST char *text)
{
  int fd, result;
  unsigned len = strlen(text);
  char path[SYS_MAXPATH];

  sprintf(path, "%c:\\%s", 'A' + drive, filename);
  if ((fd = open(path, O_RDWR | O_CREAT | O_EXCL | O_BINARY, S_IREAD | S_IWRITE)) < 0)
    return FALSE;
  result = write(fd, text, len);
  close(fd);
  return (result >= 0) && ((unsigned)result == len);
}

/* create a default CONFIG.SYS on the destination drive, unless CONFIG.SYS,
   AUTOEXEC.BAT or the kernel's alternate config file already exists
 */
void createDefaultSystemConfigFiles(SYSOptions *opts)
{
  if (fileExists(opts->dstDrive, "CONFIG.SYS") ||
      fileExists(opts->dstDrive, "AUTOEXEC.BAT") ||
      fileExists(opts->dstDrive, opts->kernel.altCfgFile))
    return;

  if (opts->verbose)
    printf("Creating default CONFIG.SYS\n");
  if (!writeTextFile(opts->dstDrive, "CONFIG.SYS", defaultConfigSys) && opts->verbose)
    printf("%s: failed to create %c:\\CONFIG.SYS\n", pgm, 'A' + opts->dstDrive);
}
