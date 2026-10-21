// Projectors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_projector.obj.
// Base I3D_visual, size 0x264 (operator new in I3D_driver::CreateVisual). Only the decompiled methods are declared;
// the vtable order is not done yet. Signatures from the LS3D mangled names. Member names are guesses unless noted.

#ifndef __I3D_PROJECTOR_H
#define __I3D_PROJECTOR_H

#include "I3D\I3d_visual.h"
#include "I3D\I3d_shadow.h"   //I3D_LOCK
#include "I3D\I3d_material.h"
#include "I3D\VBManager.h"
#include "I3D\IBManager.h"

#ifndef GHIDRA_TYPES

                              //values unknown; empty enums are not valid C (Ghidra parser)
enum PROJECTOR_MODE{
};

class I3D_projector: public I3D_visual{
   friend class I3D_driver;   //CreateVisual
protected:
   unsigned char unknown_1dc[0x1e0 - 0x1dc];
   bool orthogonal;           //+0x1e0
   float unknown_1e4;         //set to 100 by the constructor
   float alpha;               //+0x1e8, not below 0
   S_vector color;            //+0x1ec, each component 0 - 1
   I3D_LOCK projector_lock;   //+0x1f8
   ITexture *texture;         //+0x1fc
   I3D_material *material;    //+0x200
   PROJECTOR_MODE mode;       //+0x204
   void *unknown_208;         //freed by the destructor
   int unknown_20c;
   int unknown_210;
   void *unknown_214;         //freed by the destructor
   COMPLETE_VB_STRUCT unknown_218;
   COMPLETE_IB_STRUCT unknown_224;
   int unknown_230;
   int unknown_234;
   int unknown_238;
   void *unknown_23c;         //freed by the destructor
   S_vector unknown_240;      //set to a static zero vector by the constructor
   int unknown_24c;           //set to -1 by the constructor
   int unknown_250;
   int unknown_254;           //set to 0 when the projector changes
   int unknown_258;           //set to 0 by UpdateV
   int unknown_25c;           //set to 0 when the projector changes
   float reverse_factor;      //+0x260, 0 - 1

private:
   I3D_projector();
public:
   virtual void I3DAPI SetOrthogonal(bool on);
   virtual void I3DAPI SetColor(const S_vector &color);
   virtual void I3DAPI SetTexture(ITexture *const tex);
   virtual void I3DAPI SetMaterial(I3D_material *const mat);
   virtual void I3DAPI SetAlpha(float alpha);
   virtual void I3DAPI SetReverseFactor(float factor);
   virtual void I3DAPI SetMode(PROJECTOR_MODE mode);
   virtual void I3DAPI SetProjectorLock(I3D_LOCK lock);
   virtual void UpdateV();
private:
                              //read the projector from LoadImageHandle (after the frame data)
   virtual void LoadImage();
};

#endif   //!GHIDRA_TYPES

#endif
