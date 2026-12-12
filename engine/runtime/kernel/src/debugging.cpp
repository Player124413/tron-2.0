//------------------------------------------------------------------
//
//  FILE      : Debugging.cpp
//
//  PURPOSE   : Implements the helper debugging routines.
//
//  CREATED   : August 6 1996
//
//  COPYRIGHT : 
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <stdio.h>


void DebugOut(const char *pMsg, ...) {
    
	static const uint32 knBufferSize = 2048;
	char msg[knBufferSize];
    va_list marker;


    va_start(marker, pMsg);
    LTVSNPrintF(msg, knBufferSize, pMsg, marker);
    va_end(marker);

#if defined(_WIN32) || defined(__XBOX)
    OutputDebugString(msg);
#elif defined(__ANDROID__)
    // The release build of a phone is the only build there is: without this, a run leaves no trace at
    // all until the renderer draws its first frame, and a start that fails before it looks like a
    // process that vanished. fd 2 is the log file (android_engine.cpp).
    fputs(msg, stderr);
    fputc('\n', stderr);
#else
	// __LINUX
	#if defined(__DEBUG)
		printf(msg);
	#endif
#endif
}





