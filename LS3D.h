// Engine-wide declarations (LS3DF.dll, game 1.2). The file name is a guess.
// Type and function names come from the LS3D mangled names; value names that LS3D doesn't give follow
// Insanity3D (docs/references.md). Only verified values are listed.

#ifndef __LS3D_H
#define __LS3D_H

#include "I3D\I3d_math.h"

#ifndef GHIDRA_TYPES

enum LS3D_RESULT{
   I3D_OK = 0,
   I3DERR_OUTOFMEM = 0x80000002,    //I3D_animation_set::Open after "Out of memory"
   I3DERR_UNKNOWN_80000005 = 0x80000005,  //name not known; returned when a DirectSound call fails
   I3DERR_UNKNOWN_80000007 = 0x80000007,  //name not known; I3D_material::Duplicate(NULL), invalid PRIMITIVE_TYPE
   I3DERR_UNKNOWN_8000000E = 0x8000000e,  //name not known; ITexture::Reload ("not implemented")
};

enum LS3D_CALLBACK_MESSAGE{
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
extern "C" I3D_EXPORT int __cdecl dbgPrintf(const char *fmt, ...);
extern "C" I3D_EXPORT bool __cdecl TEV(const char *title, int version);
extern bool dbg_log_disabled;    //Globals.cpp; true = dbgPrintf writes nothing (name is a guess)

#endif   //!GHIDRA_TYPES

#endif
