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
   unsigned char unknown_140[0x154 - 0x140];
   I3D_occluder *ring_next;   //+0x154, ring of the scene's occluders
   I3D_occluder *ring_prev;   //+0x158
   unsigned char unknown_15c[0x5c8 - 0x15c];
   I3D_scene *scene;          //+0x5c8, scene whose ring the occluder is in
   unsigned char unknown_5cc[0x5e0 - 0x5cc];
   I3D_occluder *next_in_sector; //+0x5e0, list of the sector's occluders (I3D_sector::first_occluder)
public:
//----------------------------
// Remove the occluder from its scene's ring, then add it to the ring of 'scn' (if not NULL).
   void AddToRemoveFromSceneRing(I3D_scene *scn);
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
