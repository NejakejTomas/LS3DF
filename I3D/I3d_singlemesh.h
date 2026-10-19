// Single meshes (skinned objects) (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_singlemesh.obj.
// Layout from the constructor 0x10054240 (size 0x22c). Only the methods used by other code are declared.

#ifndef __I3D_SINGLEMESH_H
#define __I3D_SINGLEMESH_H

#include "I3D\I3d_object.h"

#ifndef GHIDRA_TYPES

class I3D_singlemesh: public I3D_object{
protected:
   int unknown_21c;
   int unknown_220;
   int unknown_224;           //set to -300 by the constructor; incremented by I3D_singlemorph::SetWeight
   int unknown_228;           //set to -400 by the constructor

   virtual void I3DAPI UpdateBoundProc();   //LS3D: ?UpdateBoundProc@I3D_singlemesh@@MAGXXZ
};

#endif   //!GHIDRA_TYPES

#endif
