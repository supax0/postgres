/* The answers of PostgreSQL 18.7's configure for the systems of this package:
 * Linux, macOS and Windows on x86-64 and ARM64, without GSSAPI, LDAP and curl.
 * Only the settings that the files of libpq read are here. */
#if defined(__linux__)
#include <features.h>
#endif

#define PG_MAJORVERSION "18"
#define PG_VERSION "18.7"
#define PG_VERSION_NUM 180007
#define DEF_PGPORT 5432
#define DEF_PGPORT_STR "5432"
#define PG_KRB_SRVNAM "postgres"
#define BLCKSZ 8192
#define XLOG_BLCKSZ 8192
#define MEMSET_LOOP_LIMIT 1024

#define ALIGNOF_SHORT 2
#define ALIGNOF_INT 4
#define ALIGNOF_DOUBLE 8
#define MAXIMUM_ALIGNOF 8
#define SIZEOF_LONG_LONG 8
#define SIZEOF_SIZE_T 8
#define SIZEOF_VOID_P 8
#if defined(_WIN32)
#define ALIGNOF_LONG 4
#define SIZEOF_LONG 4
#else
#define ALIGNOF_LONG 8
#define SIZEOF_LONG 8
#endif

#define HAVE_SOCKLEN_T 1
#define HAVE_VISIBILITY_ATTRIBUTE 1
#define HAVE__BUILTIN_BSWAP16 1
#define HAVE__BUILTIN_BSWAP32 1
#define HAVE__BUILTIN_BSWAP64 1
#define HAVE__BUILTIN_CLZ 1
#define HAVE__BUILTIN_CTZ 1
#define HAVE__BUILTIN_TYPES_COMPATIBLE_P 1
#define HAVE__STATIC_ASSERT 1
#define PG_C_PRINTF_ATTRIBUTE printf
#define PG_CXX_PRINTF_ATTRIBUTE printf
#define pg_restrict __restrict
#define HAVE_DECL_STRNLEN 1

#if !defined(_WIN32)
#define HAVE_DECL_STRSEP 1
#define HAVE_INET_ATON 1
#define HAVE_MKDTEMP 1
#define HAVE_STRERROR_R 1
#define HAVE_STRINGS_H 1
#define HAVE_TERMIOS_H 1
#else
#define HAVE_DECL_STRSEP 0
#endif

#if defined(__linux__)
#define HAVE_DECL_FDATASYNC 1
#define HAVE_DECL_POSIX_FADVISE 1
#define HAVE_DECL_STRCHRNUL 1
#define HAVE_EXPLICIT_BZERO 1
#define HAVE_SYNC_FILE_RANGE 1
#if !defined(__GLIBC__)
#define STRERROR_R_INT 1
#endif
#else
#define HAVE_DECL_FDATASYNC 0
#define HAVE_DECL_POSIX_FADVISE 0
#define HAVE_DECL_STRCHRNUL 0
#endif

#if defined(__APPLE__)
#define HAVE_DECL_MEMSET_S 1
#define HAVE_DECL_STRLCAT 1
#define HAVE_DECL_STRLCPY 1
#define HAVE_DECL_TIMINGSAFE_BCMP 1
#define HAVE_GETPEEREID 1
#define HAVE_SYS_UCRED_H 1
#define HAVE_XLOCALE_H 1
#define STRERROR_R_INT 1
#else
#define HAVE_DECL_MEMSET_S 0
#define HAVE_DECL_STRLCAT 0
#define HAVE_DECL_STRLCPY 0
#define HAVE_DECL_TIMINGSAFE_BCMP 0
#endif
