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
};

enum LS3D_CALLBACK_MESSAGE{
};

                              //load-progress callback (I3D_animation_set::Open, ...)
typedef void I3DAPI LS3D_CALLBACK_PROC(LS3D_CALLBACK_MESSAGE, unsigned int, unsigned int, void *context);

class IGraph;
class I3D_driver;
class ISND_driver;

//----------------------------
// Exported functions (Globals.cpp).
extern "C" I3D_EXPORT int GetEngineVersion();
extern "C" I3D_EXPORT IGraph *GetIGraph();
extern "C" I3D_EXPORT ISND_driver *ISndGetDriver();
extern "C" I3D_EXPORT I3D_driver *I3DGetDriver();

#endif   //!GHIDRA_TYPES

#endif
