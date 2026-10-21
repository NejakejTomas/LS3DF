// Portals between sectors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_portal.obj.
// Only partly known. LS3DF vtable (0x1009c738, 2 entries): SetOn, IsOn (LS3D also had DebugDraw).

#ifndef __I3D_PORTAL_H
#define __I3D_PORTAL_H

#include "I3D\I3d_frame.h"

                              //prt_flags
#define PRTF_ON               0x00000004
#define PRTF_IN_PORTAL        0x00000080  //guess; lies on another portal of the same sector (error)

#define PORTAL_MAX_VERTICES   8     //size of the vertex arrays

#ifndef GHIDRA_TYPES

class I3D_scene;
class I3D_sector;

class I3D_portal{
   friend class I3D_scene;    //MakeReadySectors walks the portal ring
   friend void __fastcall UpdatePortalInterconnection(I3D_scene*);
   friend class I3D_sector;   //LoadImage creates the sector's portals
   int num_vertices;          //+0x04
   unsigned int prt_flags;    //+0x08; LoadImage reads it and the 0x1c + num_vertices * 12 bytes after it
   int unknown_0c;
   unsigned char unknown_10[0x24 - 0x10];
   S_vector vertices[PORTAL_MAX_VERTICES];   //+0x24, in the space of the sector
   S_vector world_vertices[PORTAL_MAX_VERTICES];   //+0x84 (UpdatePortal)
   S_plane plane;             //+0xe4, plane of world_vertices
   I3D_sector *sector;        //+0xf4, sector the portal belongs to (name is a guess)
   I3D_sector *connect_sector;//+0xf8, sector the portal leads into (name from Insanity3D)
   I3D_portal *connect_portal;//+0xfc, portal we are connected to (name from Insanity3D)
   I3D_portal *ring_next;     //+0x100, ring of the scene's portals
   I3D_portal *ring_prev;     //+0x104
   bool unknown_108;
   I3D_scene *scene;          //+0x10c, scene whose ring the portal is in
   S_vector center;           //+0x110, center of the bounding box of world_vertices
   float radius;              //+0x11c, half the box diagonal
                              //size 0x150 (operator new in I3D_sector::LoadImage)
   unsigned char unknown_120[0x150 - 0x120];

   I3D_portal();
public:
//----------------------------
// Move the portal from its scene's portal ring into the ring of 'scn' (NULL = only remove it).
   void AddToSceneRing(I3D_scene *scn);

//----------------------------
// Transform the vertices by the sector's world matrix; update the center, radius and plane.
   void UpdatePortal();

//----------------------------
// Load the portal's state from the image file (LoadImageHandle).
   void LoadImage();

//----------------------------
// Switch the portal and its connected portal on or off.
   virtual void I3DAPI SetOn(bool on);

//----------------------------
   virtual bool I3DAPI IsOn() const;
};

//----------------------------
// Connect the portals of the scene that lie on each other; give every other portal the sector its
// first vertex is in (the primary sector if none).
void __fastcall UpdatePortalInterconnection(I3D_scene *scn);

#endif   //!GHIDRA_TYPES

#endif
