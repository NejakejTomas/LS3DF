// Portals between sectors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_portal.obj.
// Only partly known. LS3DF vtable (0x1009c738, 2 entries): SetOn, IsOn (LS3D also had DebugDraw).

#ifndef __I3D_PORTAL_H
#define __I3D_PORTAL_H

#include "I3D\I3d_frame.h"

                              //prt_flags
#define PRTF_OCCLUDED         0x00000002  //hidden by an occluder (OCCL_PrepareSector2; name is a guess)
#define PRTF_ON               0x00000004
#define PRTF_VISITED          0x00000008  //reached by ParsePortalsInSector in this frame (name is a guess)
#define PRTF_0010             0x00000010  //meaning not known; a portal farther than far_dist is not used
#define PRTF_DIVIDES_SECTOR   0x00000020  //error found by UpdatePortalInterconnection (name is a guess)
#define PRTF_IN_PORTAL        0x00000080  //guess; lies on another portal of the same sector (error)

                              //clip_flags (names are guesses)
#define PRTCLIP_SOME_BEHIND   0x01  //a vertex is behind the camera
#define PRTCLIP_ALL_BEHIND    0x02  //all vertices are behind the camera

#define PORTAL_MAX_VERTICES   8     //size of the vertex arrays

#ifndef GHIDRA_TYPES

class I3D_scene;
class I3D_sector;

class I3D_portal{
   friend class I3D_scene;    //MakeReadySectors walks the portal ring
   friend void __fastcall UpdatePortalInterconnection(I3D_scene*);
                              //the occlusion code in I3d_occluder.cpp
   friend void __fastcall OCCL_PrepareSector2(I3D_sector*);
   friend void __fastcall ProcessPortals(I3D_scene*);
   friend void __fastcall ParsePortalsInSector(I3D_sector*, I3D_portal*);
   friend void __fastcall ParsePortal(I3D_portal*, I3D_portal*, bool);
   friend void __fastcall CullThruPortal(I3D_frame*, I3D_portal*, unsigned int);
   friend bool IsPortalHidden(const class I3D_occluder*, const I3D_portal*);
   friend class I3D_sector;   //LoadImage creates the sector's portals
   int num_vertices;          //+0x04
   unsigned int prt_flags;    //+0x08; LoadImage reads it and the 0x1c + num_vertices * 12 bytes after it
   float far_dist;            //+0x0c, square of the distance from which the portal is "far" (0 = never);
                              // a far portal culls only coarsely (name is a guess)
   unsigned char unknown_10[0x24 - 0x10];
   S_vector vertices[PORTAL_MAX_VERTICES];   //+0x24, in the space of the sector
   S_vector world_vertices[PORTAL_MAX_VERTICES];   //+0x84 (UpdatePortal)
   S_plane plane;             //+0xe4, plane of world_vertices
   I3D_sector *sector;        //+0xf4, sector the portal belongs to (name is a guess)
   I3D_sector *connect_sector;//+0xf8, sector the portal leads into (name from Insanity3D)
   I3D_portal *connect_portal;//+0xfc, portal we are connected to (name from Insanity3D)
   I3D_portal *ring_next;     //+0x100, ring of the scene's portals
   I3D_portal *ring_prev;     //+0x104
   unsigned char clip_flags;  //+0x108, PRTCLIP_..., set by ParsePortal
   I3D_scene *scene;          //+0x10c, scene whose ring the portal is in
   S_vector center;           //+0x110, center of the bounding box of world_vertices
   float radius;              //+0x11c, half the box diagonal
                              //screen rectangle of the portal (x, y in -1 .. 1; ParsePortal; names are guesses)
   S_vector rect_min, rect_max;  //+0x120
                              //+0x138, the rectangle clipped by the portals the camera looks through
   S_vector clip_min, clip_max;
                              //size 0x150 (operator new in I3D_sector::LoadImage)

   I3D_portal();

//----------------------------
// Disconnect the portal from its connected portal.
   ~I3D_portal();             //LS3D: ??1I3D_portal@@AAE@XZ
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

//----------------------------
// Find the frames the camera sees through the portals, starting in the camera's sector, and the frames of the
// scene's extra sectors; the visible frames get the current RenderNumber and are linked into the lists of their
// sectors.
void __fastcall ProcessPortals(I3D_scene *scn);

#endif   //!GHIDRA_TYPES

#endif
