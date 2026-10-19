// Projectors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_projector.obj.
// Base I3D_visual. Only the decompiled methods are declared; the vtable order is not done yet. Signatures from
// the LS3D mangled names. Member names are guesses unless noted.

#ifndef __I3D_PROJECTOR_H
#define __I3D_PROJECTOR_H

#include "I3D\I3d_visual.h"

#ifndef GHIDRA_TYPES

class I3D_projector: public I3D_visual{
protected:
   unsigned char unknown_1dc[0x1e0 - 0x1dc];
   bool orthogonal;           //+0x1e0
   unsigned char unknown_1e1[0x1ec - 0x1e1];
   S_vector color;            //+0x1ec, each component 0 - 1
   unsigned char unknown_1f8[0x254 - 0x1f8];
   int unknown_254;           //set to 0 when the projector changes
   int unknown_258;           //set to 0 by UpdateV
   int unknown_25c;           //set to 0 when the projector changes

public:
   virtual void I3DAPI SetOrthogonal(bool on);
   virtual void I3DAPI SetColor(const S_vector &color);
   virtual void UpdateV();
};

#endif   //!GHIDRA_TYPES

#endif
