// Areas (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_area.obj.
// Only partly known: just the decompiled methods, vtable order not done yet.

#ifndef __I3D_AREA_H
#define __I3D_AREA_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

#ifndef GHIDRA_TYPES

class I3D_scene;
class I3D_sound;

class I3D_area: public I3D_frame{
   int unknown_140;           //+0x140
   int unknown_144;
   int unknown_148;
   int num_planes;            //+0x14c
   int unknown_150;
   I3D_area *ring_prev;       //+0x154, ring of the scene's areas (names are guesses)
   I3D_area *ring_next;       //+0x158
   S_plane *planes;           //+0x15c, normals point out of the area
   I3D_scene *scene;          //+0x160, scene whose ring has the area, NULL = none
   int unknown_164;           //set to -1 when the sounds change
   C_list<I3D_sound*> sounds; //+0x168
   unsigned int switch_fade_time;   //+0x178, at least 1

   friend class I3D_driver;   //CreateFrame
   I3D_area();
public:
//----------------------------
// Remove the area from the ring of its current scene, then put it into the ring of scn (if not NULL).
   void AddToRemoveFromSceneRing(I3D_scene *scn);

//----------------------------
// Check if the point is inside the area (behind all planes).
   virtual bool I3DAPI CheckPoint(const S_vector &pos);

//----------------------------
   virtual LS3D_RESULT I3DAPI DeleteSound(I3D_sound *sp);

//----------------------------
   virtual void I3DAPI SetSwitchFadeTime(unsigned int time);
};

#endif   //!GHIDRA_TYPES

#endif
