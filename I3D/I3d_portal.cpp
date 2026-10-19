#include "I3D\I3d_portal.h"
#include "I3D\I3d_scene.h"

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //LoadImage state (LS3D name; defined with the image code)
extern int LoadImageHandle;

//----------------------------

// LS3DF 0x10041890
void I3D_portal::AddToSceneRing(I3D_scene *scn){
   if(scene == scn)
      return;
   if(scene){
      --scene->num_portals;
      if(scene->portal_ring == this)
         scene->portal_ring = ring_prev;
      if(ring_next == this)
         scene->portal_ring = NULL;
      else{
         ring_next->ring_prev = ring_prev;
         ring_prev->ring_next = ring_next;
      }
   }
   scene = scn;
   if(scn){
      if(!scn->portal_ring){
         ring_next = this;
         ring_prev = this;
         scn->portal_ring = this;
      }else{
                              //insert after the scene's ring start
         scn->portal_ring->ring_next->ring_prev = this;
         ring_next = scene->portal_ring->ring_next;
         ring_prev = scene->portal_ring;
         scene->portal_ring->ring_next = this;
      }
      ++scene->num_portals;
   }
}

//----------------------------

// LS3DF 0x10041980
void I3D_portal::SetOn(bool on){
   if(on)
      prt_flags |= PRTF_ON;
   else
      prt_flags &= ~PRTF_ON;
   if(connect_portal){
      if(on)
         connect_portal->prt_flags |= PRTF_ON;
      else
         connect_portal->prt_flags &= ~PRTF_ON;
   }
}

//----------------------------

// LS3DF 0x100419d0
bool I3D_portal::IsOn() const{
   return (prt_flags & PRTF_ON) ? true : false;
}

//----------------------------

// LS3DF 0x100458f0
void I3D_portal::LoadImage(){
   num_vertices = 0;
   dtaRead(LoadImageHandle, &num_vertices, 1);
   dtaRead(LoadImageHandle, &prt_flags, num_vertices * sizeof(S_vector) + 0x1c);
}

//----------------------------
