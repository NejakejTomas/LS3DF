#include "I3D\I3d_occluder.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"

                              //sector whose occluder list is built, and the last occluder in it
                              // (names not known; set by OCCL_UpdateOcclLists)
static I3D_sector *uol_sector;   //LS3DF 0x101b43bc
static I3D_occluder *uol_last;   //LS3DF 0x101b43c8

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
