/* littlefs v2.1.0 configuration of the host firmware 1.11, force-included when the library is
   compiled (port/Makefile). The assertion, debug, warning and error output is off, as the library
   functions match the 1.11 bytes only so. LFS_NO_MALLOC: 1.11's lfs_init returns LFS_ERR_NOMEM (-12)
   for a missing read, program or lookahead buffer without allocating (lfs_malloc is a stub that
   returns NULL), and the application gives every file its own cache buffer. Name, file and attribute
   limits stay at the defaults of lfs.h (255, 2147483647, 1022), as lfs_init loads them. */
#ifndef LFS_DEFINES_H
#define LFS_DEFINES_H

#define LFS_NO_ASSERT
#define LFS_NO_DEBUG
#define LFS_NO_WARN
#define LFS_NO_ERROR
#define LFS_NO_MALLOC

#endif
