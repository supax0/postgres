/* What PostgreSQL's own build passes to every C file of libpq. */
#define FRONTEND 1
#define SO_MAJOR_VERSION 5
#define JSONAPI_USE_PQEXPBUFFER 1
/* postgres_tls.c is the TLS implementation. */
#define USE_SSL 1

#if defined(__linux__)
#define _GNU_SOURCE 1
#elif defined(_WIN32)
#define WIN32 1
#define WINDOWS 1
#define __WINDOWS__ 1
#define __WIN32__ 1
#define _CRT_SECURE_NO_DEPRECATE 1
#define _CRT_NONSTDC_NO_DEPRECATE 1
#endif

#pragma jisr include "config"
#pragma jisr include "postgresql/interfaces/libpq"
#pragma jisr include "postgresql/port"
#pragma jisr include "postgresql/include"
#if defined(_WIN32)
#pragma jisr include "postgresql/include/port/win32"
#pragma jisr include "postgresql/include/port/win32_msvc"
#endif
