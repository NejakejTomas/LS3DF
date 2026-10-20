// Camera frame (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_camera.obj.
// Minimal stand-in: only what the decompiled methods use. Member names are not known; the vtable order is
// not done yet.

#ifndef __I3D_CAMERA_H
#define __I3D_CAMERA_H

#include "I3D\I3d_frame.h"

#ifndef GHIDRA_TYPES

class I3D_sector;
class I3D_light;
class I3D_scene;

class I3D_camera: public I3D_frame{
   friend class I3D_sector;   //I3D_sector::DeleteSound reads curr_sector
   friend class I3D_mirror;   //TestVisibility reads the FOV and the view matrix
   friend class I3D_scene;    //TransformPoints reads unknown_1e4
   friend void __fastcall FogProcess(unsigned char*, float*, unsigned int, unsigned int, I3D_light*, int);
                              //+0x140, copied by Duplicate (probably FOV, ranges, ...)
   float unknown_140, unknown_144, unknown_148, unknown_14c, unknown_150, unknown_154, unknown_158;
   bool unknown_15c;          //copied by Duplicate (probably orthogonal)
   float unknown_160;
   S_matrix unknown_164;      //set to identity by Duplicate
   S_matrix unknown_1a4;
   S_matrix unknown_1e4;      //copy of unknown_1a4
   S_matrix unknown_224;      //set to identity by Duplicate
   S_matrix unknown_264;      //set to identity by Duplicate
   S_matrix unknown_2a4;      //set to identity by Duplicate
   S_matrix unknown_2e4;
   S_matrix unknown_324;      //copy of unknown_2e4
   S_matrix unknown_364;
   unsigned char unknown_3a4[0x3e4 - 0x3a4];
   int unknown_3e4;
   int unknown_3e8;
   unsigned char unknown_3ec[0x3f4 - 0x3ec];
   I3D_scene *scene;          //+0x3f4, scene of the camera; cleared by Duplicate (name is a guess)
   I3D_sector *curr_sector;   //+0x3f8, sector the camera is in (name from Insanity3D); cleared by Duplicate
   int unknown_3fc;           //cleared by Duplicate
   int unknown_400;           //cleared by Duplicate

   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);

//----------------------------
// Find the sector the camera is in.
   void UpdateSector();
};

                              //camera of the scene being rendered (LS3D name)
extern I3D_camera *pCurrentCamera;   //LS3DF 0x101c4cf8

#endif   //!GHIDRA_TYPES

#endif