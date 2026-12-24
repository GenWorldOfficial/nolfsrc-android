#ifdef _WIN32                    /* (the Windows build of the platform layer) */
#include_next <io.h>
#else
#include "nolfwin.h"
#endif
