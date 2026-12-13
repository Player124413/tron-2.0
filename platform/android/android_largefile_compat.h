#pragma once

#if defined(__ANDROID__)
#include <stdio.h>
#include <sys/types.h>

// Android's libc provides these large-file APIs, but some API-level feature-test
// macro combinations hide their declarations from libc++'s <fstream> implementation.
#ifdef __cplusplus
extern "C" {
#endif
int fseeko(FILE* stream, off_t offset, int whence);
off_t ftello(FILE* stream);
#ifdef __cplusplus
}
#endif
#endif
