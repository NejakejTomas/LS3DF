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
                              //mesh of the occluder (names are guesses; LoadImage)
   unsigned int num_vertices; //+0x140
   unsigned int num_faces;    //+0x144
   S_vector *vertices;        //+0x148
   S_vector *world_vertices;  //+0x14c, as many as vertices (not filled by LoadImage)
   unsigned short *faces;     //+0x150, 3 vertex indices per face
   I3D_occluder *ring_next;   //+0x154, ring of the scene's occluders
   I3D_occluder *ring_prev;   //+0x158
                              //made by Build() (names are guesses)
   unsigned short *neighbour_faces; //+0x15c, [num_faces * 3]: face on the other side of each face side
   unsigned char *neighbour_sides;  //+0x160, [num_faces * 3]: that face's side
   S_plane *face_planes;      //+0x164, [num_faces] (type is a guess: 16 bytes each, not set by Build)
   unsigned short *unknown_168;  //[num_faces], cleared by Build
   unsigned char unknown_16c[0x39c - 0x16c];
   unsigned int unknown_39c;
   unsigned char unknown_3a0[0x5b0 - 0x3a0];
   unsigned int unknown_5b0;
   unsigned char unknown_5b4[0x5c4 - 0x5b4];
   unsigned int unknown_5c4;
   I3D_scene *scene;          //+0x5c8, scene whose ring the occluder is in
   S_vector unknown_5cc;      //+0x5cc
   float unknown_5d8;         //set to 1.0 by Build()
   unsigned int unknown_5dc;
   I3D_occluder *next_in_sector; //+0x5e0, list of the sector's occluders (I3D_sector::first_occluder)
   unsigned int unknown_5e4;
   unsigned int unknown_5e8;

   I3D_occluder();

//----------------------------
// Find the neighbour face of each face side (sides with the same two vertices); clear unknown_168.
   LS3D_RESULT Build();

//----------------------------
// Read the frame and the occluder mesh, then Build().
   virtual void LoadImage();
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
