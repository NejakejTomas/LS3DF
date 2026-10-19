// Billboards (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_billboard.obj.
// Base I3D_object (mesh at +0x1e0). Only the decompiled methods are declared; the vtable order is not done yet.

#ifndef __I3D_BILLBOARD_H
#define __I3D_BILLBOARD_H

#include "I3D\I3d_object.h"

                              //vis_flags; name not known
#define VISF_20000            0x00020000

#ifndef GHIDRA_TYPES

class I3D_billboard: public I3D_object{
private:
//----------------------------
// Make the bounding box a cube from the smallest to the largest coordinate of the mesh's box (the
// billboard turns), with the mesh's sphere.
   virtual void I3DAPI UpdateBoundProc();
};

#endif   //!GHIDRA_TYPES

#endif
