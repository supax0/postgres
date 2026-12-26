/* What configure links to the header of the system. */
#if defined(_WIN32)
#include "port/win32.h"
#elif defined(__APPLE__)
#include "port/darwin.h"
#else
#include "port/linux.h"
#endif
