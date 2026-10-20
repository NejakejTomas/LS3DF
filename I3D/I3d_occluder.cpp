#include "I3D\I3d_occluder.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"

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
   unknown_140 = 0;
   unknown_144 = 0;
   next_in_sector = NULL;
   unknown_5e4 = 0;
   unknown_168 = 0;
   unknown_14c = 0;
   unknown_148 = 0;
   unknown_150 = 0;
   unknown_160 = 0;
   unknown_15c = 0;
   unknown_164 = 0;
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