#include <string.h>
#include "I3D\I3d_occluder.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include "I3D\Load.h"
#include "XSBTree.h"

                              //one side of a face, sorted by its two vertices (LS3D type name; member names
                              // are guesses)
struct TRISIDE2{
   unsigned int key;          //vertex indices of the side: the smaller one in the high word
   unsigned short face;
   unsigned short side;       //0 .. 2
};

                              //key of the face side from v0 to v1
inline unsigned int SideKey(unsigned short v0, unsigned short v1){
   return v0 < v1 ? (v0 << 16) | v1 : (v1 << 16) | v0;
}

                              //sector whose occluder list is built, and the last occluder in it
                              // (names not known; set by OCCL_UpdateOcclLists)
                              //initial value of I3D_occluder::unknown_5cc (name not known)
static S_vector occl_init_vector(0.0f, 0.0f, 0.0f);   //LS3DF 0x101b43b0
static I3D_sector *uol_sector;   //LS3DF 0x101b43bc
static I3D_occluder *uol_last;   //LS3DF 0x101b43c8

//----------------------------

// LS3DF 0x1003a430
I3D_occluder::I3D_occluder(){
   frm_flags |= FRMF_08000000;
   unknown_39c = 0;
   unknown_5b0 = 0;
   unknown_5c4 = 0;
   ring_prev = NULL;
   ring_next = NULL;
   num_vertices = 0;
   num_faces = 0;
   next_in_sector = NULL;
   unknown_5e4 = 0;
   unknown_168 = NULL;
   world_vertices = NULL;
   vertices = NULL;
   faces = NULL;
   neighbour_sides = NULL;
   neighbour_faces = NULL;
   face_planes = NULL;
   scene = NULL;
   frm_flags |= 0x00100000;   //meaning not known
   type = FRAME_OCCLUDER;
   unknown_5cc = occl_init_vector;
   unknown_5d8 = 0;
   unknown_5dc = 0;
   unknown_5e8 = 0;
}

//----------------------------

// LS3DF 0x1003a650
void I3D_occluder::AddToRemoveFromSceneRing(I3D_scene *scn){
   if(scene && ring_next){
      if(scene->occluder_ring == this)
         scene->occluder_ring = ring_prev;
      if(ring_next == this)
         scene->occluder_ring = NULL;
      else{
         ring_next->ring_prev = ring_prev;
         ring_prev->ring_next = ring_next;
      }
      --scene->num_occluders;
      scene->occl_lists_dirty = true;
      scene = NULL;
   }
   if(scn){
      scene = scn;
      if(!scn->occluder_ring){
         ring_next = this;
         ring_prev = this;
         scn->occluder_ring = this;
      }else{
                              //insert after the scene's ring start
         scn->occluder_ring->ring_next->ring_prev = this;
         ring_next = scene->occluder_ring->ring_next;
         ring_prev = scene->occluder_ring;
         scene->occluder_ring->ring_next = this;
      }
      ++scene->num_occluders;
      scene->unknown_274 = true;
      scene->occl_lists_dirty = true;
   }
}

//----------------------------

                              //not 100%: other stack layout (LS3DF's frame is 8 bytes bigger) and register use
// LS3DF 0x1003ad90
LS3D_RESULT I3D_occluder::Build(){
   XSBTree<TRISIDE2> sides(num_faces * 3);
   neighbour_faces = new unsigned short[num_faces * 3];
   neighbour_sides = new unsigned char[num_faces * 3];
   face_planes = new S_plane[num_faces];
   unknown_168 = new unsigned short[num_faces];
   if(!sides.IsValid() || !neighbour_faces || !neighbour_sides || !face_planes || !unknown_168){
      dbgPrintf("!! Out of memory !!    i3d_occluder::Build [3]");
      return I3DERR_OUTOFMEM;
   }
                              //sort the sides of all faces: sides with the same vertices end in one ring
   const unsigned short *f = faces;
   for(unsigned int i = 0; i < num_faces; i++, f += 3){
      TRISIDE2 ts;
      ts.face = i;
      ts.side = 0;
      ts.key = SideKey(f[0], f[1]);
      sides.Add(ts);
      ts.side = 1;
      ts.key = SideKey(f[1], f[2]);
      sides.Add(ts);
      ts.side = 2;
      ts.key = SideKey(f[2], f[0]);
      sides.Add(ts);
   }
                              //the neighbour of a side is the next side in its ring (itself if none)
   XSBTree<TRISIDE2>::_NODE *node = sides.Begin();
   for(int num = sides.Size(); num; num--, node++){
      int index = node->data.face * 3 + node->data.side;
      neighbour_faces[index] = node->next->data.face;
      neighbour_sides[index] = (unsigned char)node->next->data.side;
   }
   memset(unknown_168, 0, num_faces * sizeof(unsigned short));
   unknown_5d8 = 1.0f;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1003bec0
void __fastcall UOL_EnumProc(I3D_frame *frm){
   for(I3D_frame *child = frm->first_child; child; child = child->next_sibling){
      I3D_FRAME_TYPE type = child->type;
                              //cameras and sectors are skipped with their children
      if(type == FRAME_CAMERA || type == FRAME_SECTOR)
         continue;
      if(type == FRAME_OCCLUDER){
         I3D_occluder *occ = (I3D_occluder*)child;
         if(!uol_sector->first_occluder)
            uol_sector->first_occluder = occ;
         else
            uol_last->next_in_sector = occ;
         uol_last = occ;
         occ->next_in_sector = NULL;
      }
      UOL_EnumProc(child);
   }
}

//----------------------------

                              //add the occluders under the children of sct to the occluder list of sct (the
                              // same as UOL_EnumProc(sct), written out: LS3DF has this code twice in
                              // OCCL_UpdateOcclLists)
#define UPDATE_SECTOR_OCCLUDERS(sct) \
   uol_sector = sct; \
   (sct)->first_occluder = NULL; \
   for(I3D_frame *child = (sct)->first_child; child; child = child->next_sibling){ \
      I3D_FRAME_TYPE type = child->type; \
      if(type == FRAME_CAMERA || type == FRAME_SECTOR) \
         continue; \
      if(type == FRAME_OCCLUDER){ \
         I3D_occluder *occ = (I3D_occluder*)child; \
         if(!uol_sector->first_occluder) \
            uol_sector->first_occluder = occ; \
         else \
            uol_last->next_in_sector = occ; \
         uol_last = occ; \
         occ->next_in_sector = NULL; \
      } \
      UOL_EnumProc(child); \
   }

// LS3DF 0x1003bf30
void __fastcall OCCL_UpdateOcclLists(I3D_scene *scn){
   if(!scn->occl_lists_dirty)
      return;
   int i = scn->num_sectors;
   I3D_sector *sct = scn->first_sector;
   while(i--){
      UPDATE_SECTOR_OCCLUDERS(sct);
      sct = sct->next_sector;
   }
   sct = scn->primary_sector;
   {
      UPDATE_SECTOR_OCCLUDERS(sct);
   }
   scn->occl_lists_dirty = false;
}

#undef UPDATE_SECTOR_OCCLUDERS

//----------------------------

// LS3DF 0x1003c9b0
void I3D_occluder::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, &num_vertices, sizeof(num_vertices) + sizeof(num_faces));
   vertices = new S_vector[num_vertices];
   world_vertices = new S_vector[num_vertices];
   faces = new unsigned short[num_faces * 3];
   if(!vertices || !faces || !world_vertices){
      delete[] vertices;
      vertices = NULL;
      num_vertices = 0;
      delete[] world_vertices;
      world_vertices = NULL;
      delete[] faces;
      faces = NULL;
      num_faces = 0;
      dbgPrintf("!! Out of memory  I3D_occluder::LoadImage() %s  %s", GetName(), ImageFileName);
      ImageErrFlg = I3DERR_OUTOFMEM;
      return;
   }
   dtaRead(LoadImageHandle, vertices, num_vertices * sizeof(S_vector));
   dtaRead(LoadImageHandle, faces, num_faces * 3 * sizeof(unsigned short));
   LS3D_RESULT ret = Build();
   if(ret)
      ImageErrFlg = ret;
}