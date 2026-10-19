// Graphics interface (LS3DF.dll, game 1.2). The file name is a guess.
// Only the decompiled methods are declared; the vtable order is not done yet.

#ifndef __IGRAPH_H
#define __IGRAPH_H

#include "LS3D.h"

#ifndef GHIDRA_TYPES

class IGraph{
public:
   virtual bool I3DAPI TestKey(unsigned char key);
   virtual void I3DAPI NullTimer();
};

#endif   //!GHIDRA_TYPES

#endif
