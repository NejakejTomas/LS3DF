// Occluders (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_occluder.obj.
// Only partly known (LS3D vtable ??_7I3D_occluder@@6B@: one base, I3D_frame). Only the decompiled methods are
// declared; the vtable order is not done yet.

#ifndef __I3D_OCCLUDER_H
#define __I3D_OCCLUDER_H

#include "I3D\I3d_frame.h"

#ifndef GHIDRA_TYPES

class I3D_scene;

class I3D_occluder: public I3D_frame{
   friend void __fastcall UOL_EnumProc(I3D_frame *frm);
   friend void __fastcall OCCL_UpdateOcclLists(I3D_scene *scn);
   friend class I3D_driver;
   friend class I3D_sector;   //MakeReady sets unknown_5e4
   unsigned int unknown_140;  //+0x140, meaning of the unknown members not known
   unsigned int unknown_144;
   unsigned int unknown_148;
   unsigned int unknown_14c;
   unsigned int unknown_150;
   I3D_occluder *ring_next;   //+0x154, ring of the scene's occluders
   I3D_occluder *ring_prev;   //+0x158
   unsigned int unknown_15c;
   unsigned int unknown_160;
   unsigned int unknown_164;
   unsigned int unknown_168;
   unsigned char unknown_16c[0x39c - 0x16c];
   unsigned int unknown_39c;
   unsigned char unknown_3a0[0x5b0 - 0x3a0];
   unsigned int unknown_5b0;
   unsigned char unknown_5b4[0x5c4 - 0x5b4];
   unsigned int unknown_5c4;
   I3D_scene *scene;          //+0x5c8, scene whose ring the occluder is in
   S_vector unknown_5cc;      //+0x5cc
   unsigned int unknown_5d8;
   unsigned int unknown_5dc;
   I3D_occluder *next_in_sector; //+0x5e0, list of the sector's occluders (I3D_sector::first_occluder)
   unsigned int unknown_5e4;
   unsigned int unknown_5e8;

   I3D_occluder();
public:
//----------------------------
// Remove the occluder from its scene's ring, then add it to the ring of 'scn' (if not NULL).
   void AddToRemoveFromSceneRing(I3D_scene *scn);

//----------------------------
// Build the occluder from a mesh (faces: 3 vertex indices each).
   virtual LS3D_RESULT I3DAPI Build(const S_vector *verts, unsigned int num_verts, const unsigned short *faces,
      unsigned int num_faces, unsigned int flags);
};

//----------------------------
                              //add the occluders under 'frm' (not under cameras and sectors) to the
                              // occluder list of the current sector
void __fastcall UOL_EnumProc(I3D_frame *frm);

//----------------------------
                              //rebuild the occluder lists of the scene's sectors if they changed
void __fastcall OCCL_UpdateOcclLists(I3D_scene *scn);

#endif   //!GHIDRA_TYPES

#endif
