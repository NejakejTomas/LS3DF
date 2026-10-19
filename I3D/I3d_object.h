// Objects (visuals with a mesh) (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_object.obj.
// Only the size is known (constructor 0x100367b0; I3D_morph's morphBase starts at +0x21c).

#ifndef __I3D_OBJECT_H
#define __I3D_OBJECT_H

#include "I3D\I3d_visual.h"

#ifndef GHIDRA_TYPES

class I3D_object: public I3D_visual{
protected:
   unsigned char unknown_1dc[0x21c - 0x1dc];
};

#endif   //!GHIDRA_TYPES

#endif
