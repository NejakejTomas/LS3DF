// Engine-wide declarations (LS3DF.dll, game 1.2). The file name is a guess.
// Type and function names come from the LS3D mangled names; value names that LS3D doesn't give follow
// Insanity3D (docs/references.md). Only verified values are listed.

#ifndef __LS3D_H
#define __LS3D_H

#include "I3D\I3d_math.h"

#ifndef GHIDRA_TYPES

                              //values and meaning from I3DGetResultMessage; names from Insanity3D where the
                              // meaning is the same, the others are guesses (marked *)
enum LS3D_RESULT{
   I3D_OK = 0,
   I3DERR_NOFILE = 0x80000001,      //"File not found"
   I3DERR_OUTOFMEM,                 //"Out of memory"
   I3DERR_BADTEXTUREFORMAT,         //* "Bad texture format"
   I3DERR_BADTEXTURE,               //* "Bad texture"
   I3DERR_GENERIC,                  //"Generic error"
   I3DERR_OBJECTNOTFOUND,           //"Object not found"
   I3DERR_INVALIDPARAMS,            //"Invalid parameter"
   I3DERR_NOTLOADED,                //* "Not loaded"
   I3DERR_NOTINITIALIZED,           //"Not initialized"
   I3DERR_FILECORRUPTED,            //"File corrupted"
   I3DERR_NOFILE1,                  //"No additional file (opacity map)"
   I3DERR_CYCLICLINK,               //"Cyclic link of hierarchy"
   I3DERR_CANCELED,                 //"Enumeration canceled"
   I3DERR_UNSUPPORTED,              //"Unsupported"
   I3DERR_NO3DHARDWARE,             //* "No 3D hardware"
   I3DERR_BUFFERLOST,               //* "Sound buffer lost"
   I3DERR_USERBREAK,                //* "User break"
   I3DERR_FILESYSTEM,               //* "File system error"
   I3DERR_BADVERSION,               //* "Bad version of file"
   I3DERR_BADTIMESTAMP,             //* "Bad timestamp of file"
   I3DERR_LIMITEXCEEDED,            //* "Some limit of engine is exceeded"
};

                              //name and value from LS3DF; other messages are not known
enum LS3D_CALLBACK_MESSAGE{
   LS3DCB_PROGRESS = 8,       //loading and lightmap construction progress
};

                              //from Insanity3D (I3D2.h)
#define I3D_FAIL(n) ((LS3D_RESULT)(n) < 0)

                              //load-progress callback (I3D_animation_set::Open, ...)
typedef void I3DAPI LS3D_CALLBACK_PROC(LS3D_CALLBACK_MESSAGE, unsigned int, unsigned int, void *context);

class IGraph;
class I3D_driver;
class ISND_driver;

                              //engine singletons (Globals.cpp)
extern IGraph *pGlobalIGraph;
extern I3D_driver *pI3DDriver;
extern ISND_driver *pISndDriver;

//----------------------------
// Exported functions (Globals.cpp).
extern "C" I3D_EXPORT int __cdecl GetEngineVersion();
extern "C" I3D_EXPORT IGraph *__cdecl GetIGraph();
extern "C" I3D_EXPORT ISND_driver *__cdecl ISndGetDriver();
extern "C" I3D_EXPORT I3D_driver *__cdecl I3DGetDriver();
extern "C" I3D_EXPORT const char *__cdecl I3DGetResultMessage(LS3D_RESULT r);
extern "C" I3D_EXPORT int __cdecl dbgPrintf(const char *fmt, ...);
extern "C" I3D_EXPORT int __cdecl dbgPrintf1(const char *fmt, ...);   //dbgPrintf without the new line
extern "C" I3D_EXPORT bool __cdecl TEV(const char *title, int version);
void dbgPrintGuid(const void *guid);   //write a GUID into the log
extern bool dbg_log_disabled;    //Globals.cpp; true = dbgPrintf writes nothing (name is a guess)

#endif   //!GHIDRA_TYPES

#endif
