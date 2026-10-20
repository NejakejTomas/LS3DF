#include "I3D\I3d_area.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sound.h"

//----------------------------

// LS3DF 0x100051a0
I3D_area::I3D_area():
   sounds(32)
{
   ring_prev = ring_next = NULL;
   unknown_140 = 0;
   unknown_144 = 0;
   unknown_148 = 0;
   num_planes = 0;
   unknown_150 = 0;
   planes = NULL;
   scene = NULL;
   type = FRAME_AREA;
   frm_flags |= 0x40000;      //meaning not known
   unknown_164 = 0;
   switch_fade_time = 500;
}

// LS3DF 0x10005240
void I3D_frame::Tick(int time){
}

//----------------------------

// LS3DF 0x10005250
void I3D_area::SetSwitchFadeTime(unsigned int time){
   switch_fade_time = (time > 1) ? time : 1;
}

//----------------------------

// LS3DF 0x10005440
void I3D_area::AddToRemoveFromSceneRing(I3D_scene *scn){
   if(scene && ring_prev){
                              //remove from the ring of the old scene
      if(scene->area_ring == this)
         scene->area_ring = ring_next;
      if(ring_prev == this)
         scene->area_ring = NULL;
      else{
         ring_prev->ring_next = ring_next;
         ring_next->ring_prev = ring_prev;
      }
      --scene->num_areas;
      scene->areas_changed = true;
      scene = NULL;
   }
   if(scn){
      scene = scn;
      if(!scn->area_ring){
         ring_prev = this;
         ring_next = this;
         scn->area_ring = this;
      }else{
                              //insert before the ring's first area
         scn->area_ring->ring_prev->ring_next = this;
         ring_prev = scene->area_ring->ring_prev;
         ring_next = scene->area_ring;
         scene->area_ring->ring_prev = this;
      }
      ++scene->num_areas;
      scene->areas_changed = true;
   }
}

//----------------------------

// LS3DF 0x100059d0
bool I3D_area::CheckPoint(const S_vector &pos){
   const S_plane *pl = planes;
   for(int i = num_planes; i--; pl++){
      if(pl->normal.Dot(pos) + pl->d > 0.0f)
         return false;
   }
   return true;
}

//----------------------------

// LS3DF 0x10005b90
LS3D_RESULT I3D_area::DeleteSound(I3D_sound *sp){
   unknown_164 = -1;
   if(!sounds.exist(sp))
      return I3DERR_OBJECTNOTFOUND;
   sp->sound_areas.fast_pop(this);
   sounds.fast_pop(sp);
   return I3D_OK;
}

//----------------------------
