#include "I3D\I3d_portal.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"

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

                              //not 100%: 'this' and the destination pointer are in swapped registers
                              // (esi/edi) and the operand order of center differs (266 bytes). The
                              // out-of-line S_vector constructor and operator- calls come from VC6's inline
                              // budget: they match only with bb_min set by the constructor and bb_max by
                              // assignments, and GetNormal
// LS3DF 0x100419e0
void I3D_portal::UpdatePortal(){
   S_vector bb_min(1e6f, 1e6f, 1e6f);
   S_vector bb_max;
   bb_max.x = bb_max.y = bb_max.z = -1e6f;
   I3D_sector *sct = sector;
   int i = num_vertices;
   const S_vector *src = vertices;
   S_vector *dst = world_vertices;
   if(!(sct->frm_flags & FRMF_WMAT_VALID))
      sct->UpdateWMatrixProc();
   const S_matrix &m = sct->matrix;
   for(; i; i--, dst++){
      S_vector &v = *dst;
      v = *src++ * m;
      if(bb_min.x > v.x)
         bb_min.x = v.x;
      if(bb_min.y > v.y)
         bb_min.y = v.y;
      if(bb_min.z > v.z)
         bb_min.z = v.z;
      if(bb_max.x < v.x)
         bb_max.x = v.x;
      if(bb_max.y < v.y)
         bb_max.y = v.y;
      if(bb_max.z < v.z)
         bb_max.z = v.z;
   }
   center = (bb_max + bb_min) * .5f;
   radius = (bb_max - bb_min).Magnitude() * .5f;
                              //plane from the first, second and last vertex
   S_vector n;
   n.GetNormal(world_vertices[num_vertices - 1], world_vertices[0], world_vertices[1]);
   n.Normalize();
   plane.normal = n;
   plane.d = -n.Dot(world_vertices[num_vertices - 1]);
   if(sector)
      AddToSceneRing(sector->scene);
}

//----------------------------

// LS3DF 0x100458f0
void I3D_portal::LoadImage(){
   num_vertices = 0;
   dtaRead(LoadImageHandle, &num_vertices, 1);
   dtaRead(LoadImageHandle, &prt_flags, num_vertices * sizeof(S_vector) + 0x1c);
}

//----------------------------
