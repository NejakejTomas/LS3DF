// Occluders (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_occluder.obj.
// The vtable matches LS3DF (0x1009c420); LS3D also has DebugDraw, SaveImage and a second Build, LS3DF doesn't.

#ifndef __I3D_OCCLUDER_H
#define __I3D_OCCLUDER_H

#include "I3D\I3d_frame.h"

#ifndef GHIDRA_TYPES

class I3D_scene;
class I3D_sector;
class I3D_portal;
                              //plane in the occluder (S_plane has constructors; a member array of it would
                              // make the occluder constructor call a vector constructor)
struct S_plane_values{
   float nx, ny, nz, d;
};

                              //face_info flags
#define OCCFACE_FRONT         0x0001  //the face faces the camera (name is a guess)

                              //occ_flags (names are guesses)
#define OCCF_ACTIVE           0x02  //UpdateShadow made the planes: the occluder can hide things
#define OCCF_PORTAL_SPLIT     0x04  //the camera is on both sides of the planes of the sector's portals

#define OCC_MAX_EDGE_PLANES   35    //0x39c - 0x16c; UpdateShadow stops after 0x20 (33)
#define OCC_MAX_FRONT_PLANES  33    //0x5b0 - 0x3a0

class I3D_occluder: public I3D_frame{
   friend void __fastcall UOL_EnumProc(I3D_frame *frm);
   friend void __fastcall OCCL_UpdateOcclLists(I3D_scene *scn);
   friend class I3D_driver;
   friend class I3D_sector;   //MakeReady sets sector
   friend void __fastcall ProcessOccluders(I3D_scene *scn);
   friend void __fastcall HideOccluders(I3D_sector *sct);
   friend void __fastcall ProcessOccludersInSector(I3D_sector*);
   friend void __fastcall HideFrames(I3D_frame *frm_list);
   friend void __fastcall CTP_EnumProcFirst(I3D_frame*);
   friend bool IsPortalHidden(const I3D_occluder *occ, const I3D_portal *prt);
   friend void __fastcall OCCL_PrepareSector2(I3D_sector *sct);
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
   unsigned short *face_info; //+0x168, [num_faces] OCCFACE_... flags, cleared by Build (name is a guess)
                              //planes made by UpdateShadow from the camera's point of view (names are guesses)
   S_plane_values edge_planes[OCC_MAX_EDGE_PLANES]; //+0x16c, planes through the camera and a silhouette edge
   unsigned int num_edge_planes;   //+0x39c
   S_plane_values front_planes[OCC_MAX_FRONT_PLANES];  //+0x3a0, planes of the faces that face the camera
   unsigned int num_front_planes;  //+0x5b0
   S_plane_values view_plane; //+0x5b4, plane across the camera's view direction, behind the silhouette
   unsigned int occ_flags;    //+0x5c4, OCCF_...
   I3D_scene *scene;          //+0x5c8, scene whose ring the occluder is in
   S_vector sphere_pos;       //+0x5cc, bounding sphere in the world space (name is a guess)
   float sphere_radius;       //+0x5d8, set to 1.0 by Build() (name is a guess)
   float sphere_radius_2;     //+0x5dc, sphere_radius squared (UpdateV)
   I3D_occluder *next_in_sector; //+0x5e0, list of the sector's occluders (I3D_sector::first_occluder)
   I3D_sector *sector;        //+0x5e4, sector the occluder belongs to (name is a guess)
   float distance;            //+0x5e8, distance from the camera (name is a guess)

   I3D_occluder();

//----------------------------
// Free the mesh, leave the sector and the scene's ring.
// LS3DF 0x1003a500 I3D_occluder::`scalar deleting destructor'
   virtual ~I3D_occluder();   //LS3D: ??_GI3D_occluder@@EAEPAXI@Z

//----------------------------
// Find the neighbour face of each face side (sides with the same two vertices); clear unknown_168.
   LS3D_RESULT Build();

//----------------------------
// Read the frame and the occluder mesh, then Build().
   virtual void LoadImage();
public:
//----------------------------
// Transform the vertices to world space, make the face planes and the bounding sphere.
   virtual void UpdateV();

//----------------------------
// Make the planes of the shadow volume (what the occluder hides) for the current camera, or add the occluder
// to the ring of its scene if it is not in one.
   void UpdateShadow();

//----------------------------
// Remove the occluder from its scene's ring, then add it to the ring of 'scn' (if not NULL).
   void AddToRemoveFromSceneRing(I3D_scene *scn);

//----------------------------
// Link to frm; the occluder moves to the ring of the scene of frm (its owner, or the scene of the first sector
// up the tree). Returns the result of I3D_frame::LinkTo.
   virtual LS3D_RESULT I3DAPI LinkTo(I3D_frame *frm, unsigned int flags);

//----------------------------
// Copy the frame and, from another occluder, its mesh (Build). Returns the result of I3D_frame::Duplicate.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);

//----------------------------
// Build the occluder from a copy of a mesh (faces: 3 vertex indices each; vertex_stride: bytes from one vertex
// to the next), then Build().
   virtual LS3D_RESULT I3DAPI Build(const S_vector *verts, unsigned int num_verts, const unsigned short *src_faces,
      unsigned int num_src_faces, unsigned int vertex_stride);
};

//----------------------------
                              //add the occluders under 'frm' (not under cameras and sectors) to the
                              // occluder list of the current sector
void __fastcall UOL_EnumProc(I3D_frame *frm);

//----------------------------
                              //rebuild the occluder lists of the scene's sectors if they changed
void __fastcall OCCL_UpdateOcclLists(I3D_scene *scn);

//----------------------------
                              //clear OCCF_ACTIVE of the occluders in the sector's list that are hidden by other
                              // ones, update the occluder lists of the sectors (the occluders are sorted by the
                              // distance from the camera)
void __fastcall ProcessOccluders(I3D_scene *scn);

//----------------------------
                              //prepare the occluders of a sector for rendering: UpdateShadow, OCCF_PORTAL_SPLIT
                              // and the portals that the occluders hide
void __fastcall OCCL_PrepareSector2(I3D_sector *sct);

#endif   //!GHIDRA_TYPES

#endif
