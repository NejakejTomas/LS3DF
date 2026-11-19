// Areas (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_area.obj.
// Virtual methods in LS3DF vtable order (0x1009b460).

#ifndef __I3D_AREA_H
#define __I3D_AREA_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

#ifndef GHIDRA_TYPES

class I3D_scene;
class I3D_sound;

class I3D_area: public I3D_frame{
   unsigned int num_verts;    //+0x140
   S_vector *verts;           //+0x144, local space
   S_vector *world_verts;     //+0x148, made by UpdateV
   unsigned int num_planes;   //+0x14c, one plane per face
   unsigned short *faces;     //+0x150, 3 vertex indices per face
   I3D_area *ring_prev;       //+0x154, ring of the scene's areas (names are guesses)
   I3D_area *ring_next;       //+0x158
   S_plane *planes;           //+0x15c, world space, normals point out of the area
   I3D_scene *scene;          //+0x160, scene whose ring has the area, NULL = none
   int last_change_count;     //+0x164, change_count at the last Render; set to -1 when the sounds change
   C_list<I3D_sound*> sounds; //+0x168
   unsigned int switch_fade_time;   //+0x178, at least 1

   friend class I3D_driver;   //CreateFrame
   I3D_area();

//----------------------------
// Remove the area from its sounds and from the scene's ring.
// LS3DF 0x10005290 I3D_area::`scalar deleting destructor'
   virtual ~I3D_area();       //LS3D: ??_GI3D_area@@EAEPAXI@Z

//----------------------------
// Not supported for areas: only print a warning.
   virtual void SaveImage();
   virtual void LoadImage();
public:
//----------------------------
// Remove the area from the ring of its current scene, then put it into the ring of scn (if not NULL).
   void AddToRemoveFromSceneRing(I3D_scene *scn);

//----------------------------
// Link to frm; the area moves to the ring of frm's scene.
   virtual LS3D_RESULT I3DAPI LinkTo(I3D_frame *frm, unsigned int flags);

//----------------------------
// Copy the frame and, from an area, its geometry.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);

//----------------------------
// Make the world vertices and the face planes.
   virtual void UpdateV();

//----------------------------
// Set the geometry. vert_stride = distance of the vertices in bytes.
   virtual LS3D_RESULT I3DAPI Build(const S_vector *src_verts, unsigned int src_num_verts,
      const unsigned short *src_faces, unsigned int num_faces, unsigned int vert_stride);

//----------------------------
// Add a sound to the area (and the area to the sound), if not there yet.
   virtual void I3DAPI AddSound(I3D_sound *sp);

//----------------------------
   virtual LS3D_RESULT I3DAPI DeleteSound(I3D_sound *sp);

//----------------------------
// Check if the point is inside the area (behind all planes).
   virtual bool I3DAPI CheckPoint(const S_vector &pos);

//----------------------------
// LS3DF 0x10005250
   virtual void I3DAPI SetSwitchFadeTime(unsigned int time){ switch_fade_time = (time > 1) ? time : 1; }

//----------------------------
// LS3DF 0x10005280
   virtual unsigned int I3DAPI GetSwitchFadeTime(){ return switch_fade_time; }
};

#endif   //!GHIDRA_TYPES

#endif
