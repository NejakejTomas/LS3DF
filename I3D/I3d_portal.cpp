#include "I3D\I3d_portal.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include <math.h>

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //LoadImage state (LS3D name; defined with the image code)
extern int LoadImageHandle;

int portalVersion;            //LS3DF 0x101b4f28, incremented for each new portal (LS3D name)

//----------------------------

// LS3DF 0x10041800
I3D_portal::I3D_portal(){
   num_vertices = 0;
   sector = NULL;
   connect_sector = NULL;
   unknown_108 = false;
   scene = NULL;
   ring_next = NULL;
   ring_prev = NULL;
   connect_portal = NULL;
   unknown_0c = 0;
   prt_flags = PRTF_ON;
   ++portalVersion;
}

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

                              //not 100%: 1632 bytes vs LS3DF's 1620; the order of the stores that set up the
                              // box and register use differ, the code order and logic match
// LS3DF 0x100450a0
void __fastcall UpdatePortalInterconnection(I3D_scene *scn){
   I3D_portal *prt = scn->portal_ring;
   if(!prt)
      return;
   do{
      if(!prt->connect_sector){
                              //look for a free portal lying on this one
         for(I3D_portal *prt1 = prt->ring_prev; prt1 != scn->portal_ring; ){
            if(prt1->connect_sector){
               prt1 = prt1->ring_prev;
               continue;
            }
                              //common bounding box and centers of both portals
            const S_vector *vp = prt->world_vertices;
            S_vector center = *vp;
            float max_x = vp->x, min_x = vp->x;
            float min_y = vp->y, max_y = min_y;
            float min_z = vp->z, max_z = min_z;
            int i;
                              //vp moves to the next vertex before the test, as in LS3DF
            for(i = prt->num_vertices - 1; vp++, i; i--){
               if(min_x > vp->x) min_x = vp->x;
               if(min_y > vp->y) min_y = vp->y;
               if(min_z > vp->z) min_z = vp->z;
               if(max_x < vp->x) max_x = vp->x;
               if(max_y < vp->y) max_y = vp->y;
               if(max_z < vp->z) max_z = vp->z;
               center.x += vp->x;
               center.y += vp->y;
               center.z += vp->z;
            }
            center *= 1.0f / (float)prt->num_vertices;

            S_vector center1(0.0f, 0.0f, 0.0f);
            vp = prt1->world_vertices;
            for(i = prt1->num_vertices; i; i--, vp++){
               S_vector v = *vp;
               if(min_x > v.x) min_x = v.x;
               if(min_y > v.y) min_y = v.y;
               if(min_z > v.z) min_z = v.z;
               if(max_x < v.x) max_x = v.x;
               if(max_y < v.y) max_y = v.y;
               if(max_z < v.z) max_z = v.z;
               center1.x += v.x;
               center1.y += v.y;
               center1.z += v.z;
            }
            center1 *= 1.0f / (float)prt1->num_vertices;
                              //give a flat box some size
            if(max_x - min_x < .01) max_x = min_x + .1;
            if(max_y - min_y < .01) max_y = min_y + .1;
            if(max_z - min_z < .01) max_z = min_z + .1;
                              //the centers must be close
            if(fabs(center1.x - center.x) > (max_x - min_x) * .1 ||
               fabs(center1.y - center.y) > (max_y - min_y) * .1 ||
               fabs(center1.z - center.z) > (max_z - min_z) * .1){
               prt1 = prt1->ring_prev;
               continue;
            }
            if(prt1->sector != prt->sector){
               prt->connect_portal = prt1;
               prt1->connect_portal = prt;
               prt->connect_sector = prt1->sector;
               prt1->connect_sector = prt->sector;
               prt->sector->connected_portals.push_back(prt1);
               prt1->sector->connected_portals.push_back(prt);
                              //done
               prt1 = scn->portal_ring;
            }else{
               prt->prt_flags |= PRTF_IN_PORTAL;
               prt1->prt_flags |= PRTF_IN_PORTAL;
               prt1 = prt1->ring_prev;
               dbgPrintf("!! Portal in portal (sector \"%s\")", prt->sector->GetName());
            }
         }
      }
      if(!prt->connect_sector){
                              //not connected: lead into the sector the portal's first vertex is in
         S_vector pos = prt->world_vertices[0];
         prt->connect_portal = NULL;
         I3D_sector *sct = scn->first_sector;
         for(int i = scn->num_sectors; i--; sct = sct->next_sector){
            if(sct->CheckPoint(pos) && sct != prt->sector){
               prt->connect_sector = sct;
               sct->connected_portals.push_back(prt);
               break;
            }
         }
         if(!prt->connect_sector){
            prt->connect_sector = scn->primary_sector;
            scn->primary_sector->connected_portals.push_back(prt);
         }
      }
      prt = prt->ring_prev;
   }while(prt != scn->portal_ring);
}

//----------------------------

// LS3DF 0x100458f0
void I3D_portal::LoadImage(){
   num_vertices = 0;
   dtaRead(LoadImageHandle, &num_vertices, 1);
   dtaRead(LoadImageHandle, &prt_flags, num_vertices * sizeof(S_vector) + 0x1c);
}

//----------------------------
