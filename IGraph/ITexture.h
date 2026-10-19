// Texture interface (LS3DF.dll, game 1.2). The file name is a guess.
// Only the decompiled methods are declared; the vtable order is not done yet.
// Member names are not known; they describe what the methods use.

#ifndef __ITEXTURE_H
#define __ITEXTURE_H

#include <windows.h>
#include <d3d8.h>
#include "LS3D.h"

#ifndef GHIDRA_TYPES

class ITexture{
   int unknown_04;
   IDirect3DTexture8 *d3d_texture;  //+0x08
   int unknown_0c;
   bool init;                 //+0x10
public:
   virtual bool I3DAPI IsInit();
   virtual void I3DAPI UpdateToVRAM(RECT *rc);
};

#endif   //!GHIDRA_TYPES

#endif
