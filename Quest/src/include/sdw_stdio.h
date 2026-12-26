#ifndef SDW_STDIO_H
#define SDW_STDIO_H
// Bionic's FILE is a typedef, not a forward-declarable struct FILE.
#ifdef __ANDROID__
#include <stdio.h>
#else
struct FILE;
#endif
#endif
