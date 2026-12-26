#include "I3D\I3d_portal.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_occluder.h"
#include "I3D\I3d_visual.h"
#include "IGraph\IGraph.h"
#include <math.h>

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //LoadImage state (LS3D name; defined with the image code)
extern int LoadImageHandle;

extern int portalVersion;     //I3d_sector.cpp; incremented for each new portal (LS3D name)
extern int sectorVersion;     //I3d_sector.cpp

//----------------------------

// LS3DF 0x10041800
I3D_portal::I3D_portal(){
   num_vertices = 0;
   sector = NULL;
   connect_sector = NULL;
   clip_flags = 0;
   scene = NULL;
   ring_next = NULL;
   ring_prev = NULL;
   connect_portal = NULL;
   far_dist = 0.0f;
   prt_flags = PRTF_ON;
   ++portalVersion;
}

//----------------------------

                              //original bug: AddToSceneRing gets the portal's own scene, so the portal is
                              // not removed from the scene's ring (harmless: ~I3D_sector removes its portals
                              // from the ring first; see docs/original-bugs.md)
// LS3DF 0x10041850
I3D_portal::~I3D_portal(){
   ++portalVersion;
   AddToSceneRing(scene);
   if(connect_portal){
      connect_portal->connect_portal = NULL;
      connect_portal = NULL;
   }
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

// LS3DF 0x100419e0
void I3D_portal::UpdatePortal(){
   S_vector bb_min(1e6f, 1e6f, 1e6f);
   S_vector bb_max(-1e6f, -1e6f, -1e6f);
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
   plane = S_plane(world_vertices[num_vertices - 1], world_vertices[0], world_vertices[1]);
   if(sector)
      AddToSceneRing(sector->scene);
}

//----------------------------
                              //portal culling (state names are ours; LS3D has no names for these statics)

                              //CullThruPortal modes: which camera frustum and ranges are used (names are guesses)
#define CTP_MODE_NORMAL       0
#define CTP_MODE_BACKDROP     0x1000
#define CTP_MODE_NEAR         0x4000

#define SECTOR_STACK_SIZE     100   //sectors ParsePortalsInSector can be in at once

extern unsigned int RenderNumber;   //I3d_driver.cpp
extern float FOVDistCorrection2;    //render.cpp (LS3D name)
extern const S_matrix *pViewProjMatrix;   //render.cpp (LS3D name)

static float ctp_front_range;   //LS3DF 0x101b43ec, near and far range of the current mode (hash-fitted name)
static float ctp_view_d;       //LS3DF 0x101b43f0, distance of the view plane
static float portal_plane_d[4];   //LS3DF 0x101b43f4, distances of the four side planes (hash-fitted name)
static bool ctp_far_port;    //LS3DF 0x101b4404, the portal is small or far: only the sectors are culled (hash-fitted name)
static I3D_portal *curr_ctp_port; //LS3DF 0x101b4408, portal the camera looks through, NULL = none (hash-fitted name)
static float cull_far_range;    //LS3DF 0x101b440c (hash-fitted name)
static I3D_sector *sector_stack[SECTOR_STACK_SIZE];   //LS3DF 0x101b4410, sectors being parsed
static unsigned int ctpmode;  //LS3DF 0x101b45a0, CTP_MODE_... (hash-fitted name)
                              //LS3DF has one empty dynamic initializer here (a static with an empty constructor);
                              // the only static that fits is this one, so it is an S_vector (a guess)
// LS3DF 0x10041de0 `dynamic initializer for 'ctp_cam_n''
static S_vector ctp_cam_n;    //LS3DF 0x101b45a4, normal of the view plane (hash-fitted name)
static float portal_pln_n[4][3];   //LS3DF 0x101b45b0, normals of the four side planes (hash-fitted name)
static I3D_sector *prt_sector; //LS3DF 0x101b45e0, sector whose visible list gets the frames (hash-fitted name)
static I3D_sector **sect_stack_pos;  //LS3DF 0x101b45e4 (hash-fitted name)
static bool sector_stack_over;     //LS3DF 0x101b45e8 (hash-fitted name)

                              //register of 'clip' in the __asm blocks: current compilers keep their stack address in
                              // ebx (warning C4731, crash)
#if _MSC_VER > 1200
#define CLIP_REG ecx
#else
#define CLIP_REG ebx
#endif

//----------------------------
                              //first pass on the frames under 'root' in this frame: test them against the view
                              // ranges (and without a portal against the side planes); set the occluders'
                              // distances and FRMF_IN_VIEW of the occluders in view when 'root' is a sector
// LS3DF 0x10041df0
void __fastcall CTP_EnumProcFirst(I3D_frame *root){
                              //invented: inline weight for LS3DF's inline decisions in the occluder planes
                              // (330 to 354 work; todo): the original has about 680 cost units more code that
                              // compiles to nothing (maybe a dead C version of the __asm tests, which cost
                              // almost nothing). LS3D has one statement more (a renderStats counter per tested
                              // frame); LS3DF has no render stats
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0);
   for(I3D_frame *frm = root->first_child; frm; frm = frm->next_sibling){
      frm->frm_flags &= ~(FRMF_IN_VIEW | FRMF_CLIP);
      if((frm->frm_flags & FRMF_08000000) || !(frm->frm_flags & FRMF_ON))
         continue;
      S_vector pos = frm->GetHRBoundVolW().bsphere.pos;
      float radius = frm->hr_bound_w.bsphere.radius;
      float view_dist = ctp_cam_n.x * pos.x + ctp_cam_n.y * pos.y + ctp_cam_n.z * pos.z + ctp_view_d;
      if(frm->type == FRAME_VISUAL){
         float depth = view_dist + 10000.0f;
         if(depth < 0.0f)
            ((I3D_visual*)frm)->view_depth = 0.0f;
         else
            ((I3D_visual*)frm)->view_depth = depth * 1000.0f;
      }
      if(view_dist + radius < ctp_front_range)
         continue;
      if(view_dist - ctp_front_range <= radius)
         frm->frm_flags |= FRMF_CLIP;
      if(view_dist - radius > cull_far_range)
         continue;
      if(cull_far_range - view_dist <= radius)
         frm->frm_flags |= FRMF_CLIP;
      if(!curr_ctp_port){
                              //the side planes: if the sphere is in, set FRMF_CLIP when it crosses a frustum
                              // plane, mark it visible in this frame and add a visual to the visible list of
                              // prt_sector (the same code in CTP_EnumProc, as in LS3D and LS3DF)
         float d0 = portal_pln_n[0][0] * pos.x + portal_pln_n[0][1] * pos.y + portal_pln_n[0][2] * pos.z + portal_plane_d[0];
         if((d0 > -radius) == false)
            continue;
         float d1 = portal_pln_n[1][0] * pos.x + portal_pln_n[1][1] * pos.y + portal_pln_n[1][2] * pos.z + portal_plane_d[1];
         if((d1 > -radius) == false)
            continue;
         float d2 = portal_pln_n[2][0] * pos.x + portal_pln_n[2][1] * pos.y + portal_pln_n[2][2] * pos.z + portal_plane_d[2];
         if((d2 > -radius) == false)
            continue;
         float d3 = portal_pln_n[3][0] * pos.x + portal_pln_n[3][1] * pos.y + portal_pln_n[3][2] * pos.z + portal_plane_d[3];
         if((d3 > -radius) == false)
            continue;
                              //'clip': first the bits of the planes the sphere crosses (the box must be in
                              // front of them too), then the frame's FRMF_CLIP; hand-written in the original
                              // as in CTP_EnumProc (radius stays on the FPU, 'clip' is kept in ebx)
         unsigned int clip = 0;
         __asm{
            fld radius
            fcom d0
            mov CLIP_REG, clip
            fnstsw ax
            test ah, 0x41
            jne crossed0
            or CLIP_REG, 1
crossed0:
            fcom d1
            fnstsw ax
            test ah, 0x41
            jne crossed1
            or CLIP_REG, 2
crossed1:
            fcom d2
            fnstsw ax
            test ah, 0x41
            jne crossed2
            or CLIP_REG, 4
crossed2:
            fcom d3
            fnstsw ax
            test ah, 0x41
            jne crossed3
            or CLIP_REG, 8
crossed3:
            fstp st(0)
            mov clip, CLIP_REG
         }
         if(clip){
            S_vector bb_min = frm->GetHRBoundVolW().bbox.min;
            S_vector bb_max = frm->GetHRBoundVolW().bbox.max;
                              //hand-written in the original (LS3D and LS3DF: fcompp pops, sign tests on the
                              // float bits; no C form gives it): the box is outside plane i when all eight
                              // corners are behind it (d negative and not -0), else the plane's bit is
                              // cleared; asm indexes the arrays in bytes
            if(clip & 1){
               float d;
               __asm{
                  fld portal_pln_n[0]
                  fmul bb_min.x
                  fld portal_pln_n[4]
                  fmul bb_min.y
                  fld portal_pln_n[8]
                  fmul bb_min.z
                  fld portal_plane_d[0]
                  fadd st, st(3)
                  fadd st, st(2)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop0
                  fld portal_pln_n[8]
                  fmul bb_max.z
                  fsub st, st(2)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop1
                  fld portal_pln_n[4]
                  fmul bb_max.y
                  fsub st, st(4)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop2
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop2
                  fld portal_pln_n[0]
                  fmul bb_max.x
                  fsub st, st(6)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop3
                  fadd st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop3
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop3
                  fsub st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop3
                  fcompp
                  fcompp
                  fcompp
                  fstp st(0)
                  jmp p0_done
p0_pop3:
                  fstp st(0)
p0_pop2:
                  fstp st(0)
p0_pop1:
                  fstp st(0)
p0_pop0:
                  fcompp
                  fcompp
                  mov edx, clip
                  xor edx, 1
                  mov clip, edx
p0_done:
               }
            }
            if(clip & 2){
               float d;
               __asm{
                  fld portal_pln_n[12]
                  fmul bb_min.x
                  fld portal_pln_n[16]
                  fmul bb_min.y
                  fld portal_pln_n[20]
                  fmul bb_min.z
                  fld portal_plane_d[4]
                  fadd st, st(3)
                  fadd st, st(2)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop0
                  fld portal_pln_n[20]
                  fmul bb_max.z
                  fsub st, st(2)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop1
                  fld portal_pln_n[16]
                  fmul bb_max.y
                  fsub st, st(4)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop2
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop2
                  fld portal_pln_n[12]
                  fmul bb_max.x
                  fsub st, st(6)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop3
                  fadd st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop3
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop3
                  fsub st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop3
                  fcompp
                  fcompp
                  fcompp
                  fstp st(0)
                  jmp p1_done
p1_pop3:
                  fstp st(0)
p1_pop2:
                  fstp st(0)
p1_pop1:
                  fstp st(0)
p1_pop0:
                  fcompp
                  fcompp
                  mov edx, clip
                  xor edx, 2
                  mov clip, edx
p1_done:
               }
            }
            if(clip & 4){
               float d;
               __asm{
                  fld portal_pln_n[24]
                  fmul bb_min.x
                  fld portal_pln_n[28]
                  fmul bb_min.y
                  fld portal_pln_n[32]
                  fmul bb_min.z
                  fld portal_plane_d[8]
                  fadd st, st(3)
                  fadd st, st(2)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop0
                  fld portal_pln_n[32]
                  fmul bb_max.z
                  fsub st, st(2)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop1
                  fld portal_pln_n[28]
                  fmul bb_max.y
                  fsub st, st(4)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop2
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop2
                  fld portal_pln_n[24]
                  fmul bb_max.x
                  fsub st, st(6)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop3
                  fadd st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop3
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop3
                  fsub st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop3
                  fcompp
                  fcompp
                  fcompp
                  fstp st(0)
                  jmp p2_done
p2_pop3:
                  fstp st(0)
p2_pop2:
                  fstp st(0)
p2_pop1:
                  fstp st(0)
p2_pop0:
                  fcompp
                  fcompp
                  mov edx, clip
                  xor edx, 4
                  mov clip, edx
p2_done:
               }
            }
            if(clip & 8){
               float d;
               __asm{
                  fld portal_pln_n[36]
                  fmul bb_min.x
                  fld portal_pln_n[40]
                  fmul bb_min.y
                  fld portal_pln_n[44]
                  fmul bb_min.z
                  fld portal_plane_d[12]
                  fadd st, st(3)
                  fadd st, st(2)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop0
                  fld portal_pln_n[44]
                  fmul bb_max.z
                  fsub st, st(2)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop1
                  fld portal_pln_n[40]
                  fmul bb_max.y
                  fsub st, st(4)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop2
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop2
                  fld portal_pln_n[36]
                  fmul bb_max.x
                  fsub st, st(6)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop3
                  fadd st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop3
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop3
                  fsub st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop3
                  fcompp
                  fcompp
                  fcompp
                  fstp st(0)
                  jmp p3_done
p3_pop3:
                  fstp st(0)
p3_pop2:
                  fstp st(0)
p3_pop1:
                  fstp st(0)
p3_pop0:
                  fcompp
                  fcompp
                  mov edx, clip
                  xor edx, 8
                  mov clip, edx
p3_done:
               }
            }
            if(clip)
               continue;
         }
         clip = 0;
         if(!curr_ctp_port){
                              //as LS3DF: this chain pops radius into a dummy, the first one with fstp st(0)
            float fpu_pop;
            __asm{
               fld radius
               fcom d0
               mov CLIP_REG, clip
               fnstsw ax
               test ah, 0x41
               jne near_plane0
               or CLIP_REG, FRMF_CLIP
near_plane0:
               fcom d1
               fnstsw ax
               test ah, 0x41
               jne near_plane1
               or CLIP_REG, FRMF_CLIP
near_plane1:
               fcom d2
               fnstsw ax
               test ah, 0x41
               jne near_plane2
               or CLIP_REG, FRMF_CLIP
near_plane2:
               fcom d3
               fnstsw ax
               test ah, 0x41
               jne near_plane3
               or CLIP_REG, FRMF_CLIP
near_plane3:
               fstp fpu_pop
               mov clip, CLIP_REG
            }
         }else{
                              //the planes are read by whole arrays (normals[i * 5], d[i * 5]), so planes 1 - 4
                              // read other camera data (original bug, also in LS3D and LS3DF)
            const S_frustum_normal (*normals)[5];
            const float (*d)[5];
            switch(ctpmode){
            case CTP_MODE_BACKDROP:
               normals = &pCurrentCamera->frustum[I3D_FRUSTUM_BACKDROP].normals;
               d = &pCurrentCamera->frustum[I3D_FRUSTUM_BACKDROP].d;
               break;
            case CTP_MODE_NEAR:
               normals = &pCurrentCamera->frustum[I3D_FRUSTUM_NEAR].normals;
               d = &pCurrentCamera->frustum[I3D_FRUSTUM_NEAR].d;
               break;
            default:
               normals = &pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].normals;
               d = &pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].d;
            }
            if(pos.x * normals[1][0].x + pos.y * normals[1][0].y + pos.z * normals[1][0].z + d[1][0] < radius)
               clip = FRMF_CLIP;
            if(pos.x * normals[2][0].x + pos.y * normals[2][0].y + pos.z * normals[2][0].z + d[2][0] < radius)
               clip |= FRMF_CLIP;
            if(pos.x * normals[3][0].x + pos.y * normals[3][0].y + pos.z * normals[3][0].z + d[3][0] < radius)
               clip |= FRMF_CLIP;
            if(pos.x * normals[4][0].x + pos.y * normals[4][0].y + pos.z * normals[4][0].z + d[4][0] < radius)
               clip |= FRMF_CLIP;
         }
         frm->frm_flags |= clip;
         frm->last_render = RenderNumber;
         if(frm->type == FRAME_VISUAL){
            prt_sector->last_visible->next_visible = frm;
            frm->next_visible = NULL;
            prt_sector->last_visible = frm;
         }
      }else
         frm->frm_flags |= FRMF_IN_VIEW;
      if(frm->first_child)
         CTP_EnumProcFirst(frm);
   }
   if(root->type == FRAME_SECTOR){
                              //the occluders of the sector: distance from the view plane, FRMF_IN_VIEW if in
                              // the view frustum (side planes through the corners of the near plane)
      float half_x = pCurrentCamera->near_half_x * 100.0f;
      float half_y = pCurrentCamera->near_half_y * 100.0f;
      float near_z = pCurrentCamera->range_n * 100.0f;
      S_vector c0 = S_vector(-half_x, half_y, near_z) * pCurrentCamera->inv_view_matrix;
      S_vector c1 = S_vector(-half_x, -half_y, near_z) * pCurrentCamera->inv_view_matrix;
      S_vector c2 = S_vector(half_x, half_y, near_z) * pCurrentCamera->inv_view_matrix;
      S_vector c3 = S_vector(half_x, -half_y, near_z) * pCurrentCamera->inv_view_matrix;
      S_vector cam_pos = pCurrentCamera->GetMatrix()(3);
                              //invented (todo): dead code that passes &cam_pos to a call; c2 then treats cam_pos
                              // as escaped, which gives LS3DF's stack slots (as vb in I3D_occluder::UpdateShadow)
      if(false)
         dbgPrintf("", &cam_pos);
      S_plane pl_left, pl_right, pl_top, pl_bottom;
                              //the view plane; LS3DF's frame has two arrays of 5 (normals and distances, two
                              // stack slots), only element 0 used
      S_frustum_normal vf_normals[5];
      float vf_d[5];
      vf_normals[0] = pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].normals[0];
      vf_d[0] = pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].d[0];
      pl_left = S_plane(cam_pos, c0, c1);
      pl_right = S_plane(cam_pos, c3, c2);
      pl_top = S_plane(cam_pos, c2, c0);
      pl_bottom = S_plane(cam_pos, c1, c3);
      for(I3D_occluder *occ = ((I3D_sector*)root)->first_occluder; occ; occ = occ->next_in_sector){
         S_vector pos = occ->sphere_pos;
         float dist = vf_normals[0].x * pos.x + vf_normals[0].y * pos.y + vf_normals[0].z * pos.z + vf_d[0];
         occ->distance = dist;
         float near_d = occ->sphere_radius + dist;
         float far_d = dist - occ->sphere_radius;
         if(!(near_d > pCurrentCamera->range_n && far_d < pCurrentCamera->range_f))
            continue;
         float neg_radius = -occ->sphere_radius;
         if(neg_radius < pl_left.normal.Dot(pos) + pl_left.d &&
            neg_radius < pl_right.normal.Dot(pos) + pl_right.d &&
            neg_radius < pl_top.normal.Dot(pos) + pl_top.d &&
            neg_radius < pl_bottom.normal.Dot(pos) + pl_bottom.d)
            occ->frm_flags |= FRMF_IN_VIEW;
      }
   }
}

//----------------------------
                              //next passes through other portals: add the frames under 'root' that are in view
                              // and pass the side planes
// LS3DF 0x10043000
void __fastcall CTP_EnumProc(I3D_frame *root){
   if(!curr_ctp_port)
      return;
   for(I3D_frame *frm = root->first_child; frm; frm = frm->next_sibling){
      if(frm->last_render != RenderNumber){
         if(!(frm->frm_flags & FRMF_IN_VIEW))
            continue;
         S_vector pos = frm->GetHRBoundVolW().bsphere.pos;
         float radius = frm->hr_bound_w.bsphere.radius;
                              //the side planes (the same code as in CTP_EnumProcFirst)
         float d0 = portal_pln_n[0][0] * pos.x + portal_pln_n[0][1] * pos.y + portal_pln_n[0][2] * pos.z + portal_plane_d[0];
         if((d0 > -radius) == false)
            continue;
         float d1 = portal_pln_n[1][0] * pos.x + portal_pln_n[1][1] * pos.y + portal_pln_n[1][2] * pos.z + portal_plane_d[1];
         if((d1 > -radius) == false)
            continue;
         float d2 = portal_pln_n[2][0] * pos.x + portal_pln_n[2][1] * pos.y + portal_pln_n[2][2] * pos.z + portal_plane_d[2];
         if((d2 > -radius) == false)
            continue;
         float d3 = portal_pln_n[3][0] * pos.x + portal_pln_n[3][1] * pos.y + portal_pln_n[3][2] * pos.z + portal_plane_d[3];
         if((d3 > -radius) == false)
            continue;
                              //'clip': first the bits of the planes the sphere crosses (the box must be in
                              // front of them too), then the frame's FRMF_CLIP
                              //hand-written in the original, no C form gives it: radius stays on the FPU and is
                              // popped into a dummy (as Insanity3D's SphereInVF), 'clip' is kept in ebx
         float fpu_pop;
         unsigned int clip = 0;
         __asm{
            fld radius
            fcom d0
            mov CLIP_REG, clip
            fnstsw ax
            test ah, 0x41
            jne crossed0
            or CLIP_REG, 1
crossed0:
            fcom d1
            fnstsw ax
            test ah, 0x41
            jne crossed1
            or CLIP_REG, 2
crossed1:
            fcom d2
            fnstsw ax
            test ah, 0x41
            jne crossed2
            or CLIP_REG, 4
crossed2:
            fcom d3
            fnstsw ax
            test ah, 0x41
            jne crossed3
            or CLIP_REG, 8
crossed3:
            fstp fpu_pop
            mov clip, CLIP_REG
         }
         if(clip){
            S_vector bb_min = frm->GetHRBoundVolW().bbox.min;
            S_vector bb_max = frm->GetHRBoundVolW().bbox.max;
                              //hand-written in the original (LS3D and LS3DF: fcompp pops, sign tests on the
                              // float bits; no C form gives it): the box is outside plane i when all eight
                              // corners are behind it (d negative and not -0), else the plane's bit is
                              // cleared; asm indexes the arrays in bytes
            if(clip & 1){
               float d;
               __asm{
                  fld portal_pln_n[0]
                  fmul bb_min.x
                  fld portal_pln_n[4]
                  fmul bb_min.y
                  fld portal_pln_n[8]
                  fmul bb_min.z
                  fld portal_plane_d[0]
                  fadd st, st(3)
                  fadd st, st(2)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop0
                  fld portal_pln_n[8]
                  fmul bb_max.z
                  fsub st, st(2)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop1
                  fld portal_pln_n[4]
                  fmul bb_max.y
                  fsub st, st(4)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop2
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop2
                  fld portal_pln_n[0]
                  fmul bb_max.x
                  fsub st, st(6)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop3
                  fadd st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop3
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop3
                  fsub st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p0_pop3
                  fcompp
                  fcompp
                  fcompp
                  fstp st(0)
                  jmp p0_done
p0_pop3:
                  fstp st(0)
p0_pop2:
                  fstp st(0)
p0_pop1:
                  fstp st(0)
p0_pop0:
                  fcompp
                  fcompp
                  mov edx, clip
                  xor edx, 1
                  mov clip, edx
p0_done:
               }
            }
            if(clip & 2){
               float d;
               __asm{
                  fld portal_pln_n[12]
                  fmul bb_min.x
                  fld portal_pln_n[16]
                  fmul bb_min.y
                  fld portal_pln_n[20]
                  fmul bb_min.z
                  fld portal_plane_d[4]
                  fadd st, st(3)
                  fadd st, st(2)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop0
                  fld portal_pln_n[20]
                  fmul bb_max.z
                  fsub st, st(2)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop1
                  fld portal_pln_n[16]
                  fmul bb_max.y
                  fsub st, st(4)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop2
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop2
                  fld portal_pln_n[12]
                  fmul bb_max.x
                  fsub st, st(6)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop3
                  fadd st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop3
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop3
                  fsub st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p1_pop3
                  fcompp
                  fcompp
                  fcompp
                  fstp st(0)
                  jmp p1_done
p1_pop3:
                  fstp st(0)
p1_pop2:
                  fstp st(0)
p1_pop1:
                  fstp st(0)
p1_pop0:
                  fcompp
                  fcompp
                  mov edx, clip
                  xor edx, 2
                  mov clip, edx
p1_done:
               }
            }
            if(clip & 4){
               float d;
               __asm{
                  fld portal_pln_n[24]
                  fmul bb_min.x
                  fld portal_pln_n[28]
                  fmul bb_min.y
                  fld portal_pln_n[32]
                  fmul bb_min.z
                  fld portal_plane_d[8]
                  fadd st, st(3)
                  fadd st, st(2)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop0
                  fld portal_pln_n[32]
                  fmul bb_max.z
                  fsub st, st(2)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop1
                  fld portal_pln_n[28]
                  fmul bb_max.y
                  fsub st, st(4)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop2
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop2
                  fld portal_pln_n[24]
                  fmul bb_max.x
                  fsub st, st(6)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop3
                  fadd st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop3
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop3
                  fsub st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p2_pop3
                  fcompp
                  fcompp
                  fcompp
                  fstp st(0)
                  jmp p2_done
p2_pop3:
                  fstp st(0)
p2_pop2:
                  fstp st(0)
p2_pop1:
                  fstp st(0)
p2_pop0:
                  fcompp
                  fcompp
                  mov edx, clip
                  xor edx, 4
                  mov clip, edx
p2_done:
               }
            }
            if(clip & 8){
               float d;
               __asm{
                  fld portal_pln_n[36]
                  fmul bb_min.x
                  fld portal_pln_n[40]
                  fmul bb_min.y
                  fld portal_pln_n[44]
                  fmul bb_min.z
                  fld portal_plane_d[12]
                  fadd st, st(3)
                  fadd st, st(2)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop0
                  fld portal_pln_n[44]
                  fmul bb_max.z
                  fsub st, st(2)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop1
                  fld portal_pln_n[40]
                  fmul bb_max.y
                  fsub st, st(4)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop2
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop2
                  fld portal_pln_n[36]
                  fmul bb_max.x
                  fsub st, st(6)
                  fxch st(1)
                  fadd st, st(1)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop3
                  fadd st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop3
                  fsub st, st(2)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop3
                  fsub st, st(3)
                  fst d
                  mov eax, d
                  cmp eax, 0x80000000
                  jbe p3_pop3
                  fcompp
                  fcompp
                  fcompp
                  fstp st(0)
                  jmp p3_done
p3_pop3:
                  fstp st(0)
p3_pop2:
                  fstp st(0)
p3_pop1:
                  fstp st(0)
p3_pop0:
                  fcompp
                  fcompp
                  mov edx, clip
                  xor edx, 8
                  mov clip, edx
p3_done:
               }
            }
            if(clip)
               continue;
         }
         clip = 0;
         if(!curr_ctp_port){
            __asm{
               fld radius
               fcom d0
               mov CLIP_REG, clip
               fnstsw ax
               test ah, 0x41
               jne near_plane0
               or CLIP_REG, FRMF_CLIP
near_plane0:
               fcom d1
               fnstsw ax
               test ah, 0x41
               jne near_plane1
               or CLIP_REG, FRMF_CLIP
near_plane1:
               fcom d2
               fnstsw ax
               test ah, 0x41
               jne near_plane2
               or CLIP_REG, FRMF_CLIP
near_plane2:
               fcom d3
               fnstsw ax
               test ah, 0x41
               jne near_plane3
               or CLIP_REG, FRMF_CLIP
near_plane3:
               fstp fpu_pop
               mov clip, CLIP_REG
            }
         }else{
                              //the planes are read by whole arrays (normals[i * 5], d[i * 5]), so planes 1 - 4
                              // read other camera data (original bug, also in LS3D and LS3DF)
            const S_frustum_normal (*normals)[5];
            const float (*d)[5];
            switch(ctpmode){
            case CTP_MODE_BACKDROP:
               normals = &pCurrentCamera->frustum[I3D_FRUSTUM_BACKDROP].normals;
               d = &pCurrentCamera->frustum[I3D_FRUSTUM_BACKDROP].d;
               break;
            case CTP_MODE_NEAR:
               normals = &pCurrentCamera->frustum[I3D_FRUSTUM_NEAR].normals;
               d = &pCurrentCamera->frustum[I3D_FRUSTUM_NEAR].d;
               break;
            default:
               normals = &pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].normals;
               d = &pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].d;
            }
            if(pos.x * normals[1][0].x + pos.y * normals[1][0].y + pos.z * normals[1][0].z + d[1][0] < radius)
               clip = FRMF_CLIP;
            if(pos.x * normals[2][0].x + pos.y * normals[2][0].y + pos.z * normals[2][0].z + d[2][0] < radius)
               clip |= FRMF_CLIP;
            if(pos.x * normals[3][0].x + pos.y * normals[3][0].y + pos.z * normals[3][0].z + d[3][0] < radius)
               clip |= FRMF_CLIP;
            if(pos.x * normals[4][0].x + pos.y * normals[4][0].y + pos.z * normals[4][0].z + d[4][0] < radius)
               clip |= FRMF_CLIP;
         }
         frm->frm_flags |= clip;
         frm->last_render = RenderNumber;
         if(frm->type == FRAME_VISUAL){
            prt_sector->last_visible->next_visible = frm;
            frm->next_visible = NULL;
            prt_sector->last_visible = frm;
         }
      }
                              //through a small or far portal only the direct children of sectors are tested
      if(frm->first_child && (!ctp_far_port ||
         (frm->parent->type == FRAME_SECTOR && !(((I3D_sector*)frm->parent)->sct_flags & SCTF_0100))))
         CTP_EnumProc(frm);
   }
}

//----------------------------
                              //invented (todo): inline weight, costs a caller 43 or more of its inline budget and makes
                              // no code (docs/codegen.md, "Inlining")
static inline void InlinePad(){
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
}

//----------------------------
                              //set the side planes through the camera and the portal's clipped rectangle (or
                              // the corners of the near plane without a portal), then add the frames of the
                              // sector that are in view
// LS3DF 0x100437f0
void __fastcall CullThruPortal(I3D_frame *frm, I3D_portal *prt, unsigned int mode){
   InlinePad(); InlinePad(); InlinePad(); InlinePad();
   curr_ctp_port = prt;
   ctpmode = mode;
   float half_x = pCurrentCamera->near_half_x * 100.0f;
   float half_y = pCurrentCamera->near_half_y * 100.0f;
   float near_z = pCurrentCamera->range_n * 100.0f;
                              //corners of the rectangle in world space; the __asm is hand-written in the
                              // original (dead values popped with fcompp, c3 used as the center): no C form
                              // gives it
   S_vector c0, c1, c2, c3;
   S_vector cam_pos;
   if(!prt){
      S_matrix m;
      if(mode == CTP_MODE_BACKDROP)
         m = pCurrentCamera->inv_view_matrix_backdrop;
      else
         m = pCurrentCamera->inv_view_matrix;
      __asm{
                              //c3 = center of the rectangle
         fld dword ptr m[32]
         fmul near_z
         fadd dword ptr m[48]
         fstp c3.x
         fld dword ptr m[36]
         fmul near_z
         fadd dword ptr m[52]
         fstp c3.y
         fld dword ptr m[40]
         fmul near_z
         fadd dword ptr m[56]
         fstp c3.z
                              //st(3) - st(5) = half of the x side (z, y, x), st(0) - st(2) = half of the y side
         fld dword ptr m[0]
         fmul half_x
         fld dword ptr m[4]
         fmul half_x
         fld dword ptr m[8]
         fmul half_x
         fld dword ptr m[16]
         fmul half_y
         fld dword ptr m[20]
         fmul half_y
         fld dword ptr m[24]
         fmul half_y
                              //c0 = center - y - x
         fld c3.x
         fsub st, st(3)
         fsub st, st(6)
         fstp c0.x
         fld c3.y
         fsub st, st(2)
         fsub st, st(5)
         fstp c0.y
         fld c3.z
         fsub st, st(1)
         fsub st, st(4)
         fstp c0.z
                              //c1 = center + y + x
         fld c3.x
         fadd st, st(3)
         fadd st, st(6)
         fstp c1.x
         fld c3.y
         fadd st, st(2)
         fadd st, st(5)
         fstp c1.y
         fld c3.z
         fadd st, st(1)
         fadd st, st(4)
         fstp c1.z
                              //c2 = center - y + x
         fld c3.x
         fsub st, st(3)
         fadd st, st(6)
         fstp c2.x
         fld c3.y
         fsub st, st(2)
         fadd st, st(5)
         fstp c2.y
         fld c3.z
         fsub st, st(1)
         fadd st, st(4)
         fstp c2.z
                              //c3 = center + y - x
         fld c3.z
         fxch st(1)
         faddp st(1), st
         fsub st, st(3)
         fstp c3.z
         fld c3.y
         fxch st(1)
         faddp st(1), st
         fsub st, st(3)
         fstp c3.y
         fld c3.x
         fxch st(1)
         faddp st(1), st
         fsub st, st(3)
         fstp c3.x
         fcompp
         fstp st(0)
      }
                              //view plane and ranges of the mode; the backdrop is relative to the camera
                              // (written in both branches: LS3DF has the backdrop case twice)
      if(mode != CTP_MODE_BACKDROP){
         if(mode != CTP_MODE_NEAR){
            cam_pos = pCurrentCamera->GetMatrix()(3);
                              //whole-vector copy as LS3DF (S_frustum_normal is plain floats, I3d_camera.h)
            ctp_cam_n = *(const S_vector*)&pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].normals[0];
            ctp_view_d = pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].d[0];
            ctp_front_range = pCurrentCamera->range_n;
            cull_far_range = pCurrentCamera->range_f;
         }else{
            cam_pos = pCurrentCamera->GetMatrix()(3);
            ctp_cam_n = *(const S_vector*)&pCurrentCamera->frustum[I3D_FRUSTUM_NEAR].normals[0];
            ctp_view_d = pCurrentCamera->frustum[I3D_FRUSTUM_NEAR].d[0];
            ctp_front_range = pCurrentCamera->near_range_n;
            cull_far_range = pCurrentCamera->near_range_f;
         }
      }else{
         cam_pos = S_vector(0.0f, 0.0f, 0.0f);
         ctp_cam_n = *(const S_vector*)&pCurrentCamera->frustum[I3D_FRUSTUM_BACKDROP].normals[0];
         ctp_view_d = pCurrentCamera->frustum[I3D_FRUSTUM_BACKDROP].d[0];
         ctp_front_range = ((I3D_sector*)frm)->scene->backdrop_range_n;
         cull_far_range = ((I3D_sector*)frm)->scene->backdrop_range_f;
      }
   }else{
                              //a portal smaller than 10 pixels in both directions
      if(prt->clip_max.x - prt->clip_min.x < 2.0f / (float)pGlobalIGraph->Scrn_sx() * 10.0f &&
         prt->clip_max.y - prt->clip_min.y < 2.0f / (float)pGlobalIGraph->Scrn_sy() * 10.0f)
         ctp_far_port = true;
      S_matrix m;
      if(mode == CTP_MODE_BACKDROP)
         m = pCurrentCamera->inv_view_matrix_backdrop;
      else
         m = pCurrentCamera->inv_view_matrix;
      float x0 = prt->clip_min.x;
      float y0 = prt->clip_min.y;
      float x1 = prt->clip_max.x;
      float y1 = prt->clip_max.y;
      __asm{
                              //c3 = center of the rectangle
         fld dword ptr m[32]
         fmul near_z
         fadd dword ptr m[48]
         fstp c3.x
         fld dword ptr m[36]
         fmul near_z
         fadd dword ptr m[52]
         fstp c3.y
         fld dword ptr m[40]
         fmul near_z
         fadd dword ptr m[56]
         fstp c3.z
                              //as above
         fld dword ptr m[0]
         fmul half_x
         fld dword ptr m[4]
         fmul half_x
         fld dword ptr m[8]
         fmul half_x
         fld dword ptr m[16]
         fmul half_y
         fld dword ptr m[20]
         fmul half_y
         fld dword ptr m[24]
         fmul half_y
                              //c0 = center + y * y0 + x * x0
         fld c3.x
         fld y0
         fmul st, st(4)
         faddp st(1), st
         fld x0
         fmul st, st(7)
         faddp st(1), st
         fstp c0.x
         fld c3.y
         fld y0
         fmul st, st(3)
         faddp st(1), st
         fld x0
         fmul st, st(6)
         faddp st(1), st
         fstp c0.y
         fld c3.z
         fld y0
         fmul st, st(2)
         faddp st(1), st
         fld x0
         fmul st, st(5)
         faddp st(1), st
         fstp c0.z
                              //c1 = center + y * y1 + x * x1
         fld c3.x
         fld y1
         fmul st, st(4)
         faddp st(1), st
         fld x1
         fmul st, st(7)
         faddp st(1), st
         fstp c1.x
         fld c3.y
         fld y1
         fmul st, st(3)
         faddp st(1), st
         fld x1
         fmul st, st(6)
         faddp st(1), st
         fstp c1.y
         fld c3.z
         fld y1
         fmul st, st(2)
         faddp st(1), st
         fld x1
         fmul st, st(5)
         faddp st(1), st
         fstp c1.z
                              //c2 = center + y * y0 + x * x1
         fld c3.x
         fld y0
         fmul st, st(4)
         faddp st(1), st
         fld x1
         fmul st, st(7)
         faddp st(1), st
         fstp c2.x
         fld c3.y
         fld y0
         fmul st, st(3)
         faddp st(1), st
         fld x1
         fmul st, st(6)
         faddp st(1), st
         fstp c2.y
         fld c3.z
         fld y0
         fmul st, st(2)
         faddp st(1), st
         fld x1
         fmul st, st(5)
         faddp st(1), st
         fstp c2.z
                              //c3 = center + y * y1 + x * x0
         fld c3.z
         fld y1
         fmul st, st(2)
         faddp st(1), st
         fld x0
         fmul st, st(5)
         faddp st(1), st
         fstp c3.z
         fld c3.y
         fld y1
         fmul st, st(3)
         faddp st(1), st
         fld x0
         fmul st, st(6)
         faddp st(1), st
         fstp c3.y
         fld c3.x
         fld y1
         fmul st, st(4)
         faddp st(1), st
         fld x0
         fmul st, st(7)
         faddp st(1), st
         fstp c3.x
         fcompp
         fcompp
         fcompp
      }
      if(mode != CTP_MODE_BACKDROP){
         if(mode != CTP_MODE_NEAR){
            cam_pos = pCurrentCamera->GetMatrix()(3);
                              //whole-vector copy as LS3DF (S_frustum_normal is plain floats, I3d_camera.h)
            ctp_cam_n = *(const S_vector*)&pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].normals[0];
            ctp_view_d = pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL].d[0];
            ctp_front_range = pCurrentCamera->range_n;
            cull_far_range = pCurrentCamera->range_f;
         }else{
            cam_pos = pCurrentCamera->GetMatrix()(3);
            ctp_cam_n = *(const S_vector*)&pCurrentCamera->frustum[I3D_FRUSTUM_NEAR].normals[0];
            ctp_view_d = pCurrentCamera->frustum[I3D_FRUSTUM_NEAR].d[0];
            ctp_front_range = pCurrentCamera->near_range_n;
            cull_far_range = pCurrentCamera->near_range_f;
         }
      }else{
         cam_pos = S_vector(0.0f, 0.0f, 0.0f);
         ctp_cam_n = *(const S_vector*)&pCurrentCamera->frustum[I3D_FRUSTUM_BACKDROP].normals[0];
         ctp_view_d = pCurrentCamera->frustum[I3D_FRUSTUM_BACKDROP].d[0];
         ctp_front_range = ((I3D_sector*)frm)->scene->backdrop_range_n;
         cull_far_range = ((I3D_sector*)frm)->scene->backdrop_range_f;
      }
   }
                              //side planes through the camera and two corners each
   S_plane pl;
   pl = S_plane(cam_pos, c3, c0);
   *(S_vector*)portal_pln_n[0] = pl.normal;
   portal_plane_d[0] = pl.d;
   pl = S_plane(cam_pos, c2, c1);
   *(S_vector*)portal_pln_n[1] = pl.normal;
   portal_plane_d[1] = pl.d;
   pl = S_plane(cam_pos, c1, c3);
   *(S_vector*)portal_pln_n[2] = pl.normal;
   portal_plane_d[2] = pl.d;
   pl = S_plane(cam_pos, c0, c2);
   *(S_vector*)portal_pln_n[3] = pl.normal;
   portal_plane_d[3] = pl.d;
   if(!(((I3D_sector*)frm)->sct_flags & SCTF_FIRST_PASS)){
      CTP_EnumProcFirst(frm);
      ((I3D_sector*)frm)->sct_flags |= SCTF_FIRST_PASS;
   }
   CTP_EnumProc(frm);
}

//----------------------------
                              //cull the frames of a sector with a new visible list (LS3D name; inline in LS3DF)
inline void __fastcall CullThruPortal_First(I3D_frame *frm, I3D_portal *prt, unsigned int mode){
   prt_sector = (I3D_sector*)frm;
   ((I3D_sector*)frm)->last_visible = frm;
   CullThruPortal(frm, prt, mode);
}

//----------------------------
                              //project the portal to the screen, clip its rectangle by the one of 'prev_prt'
                              // (the portal we look through, NULL = the screen) and parse the sector behind it;
                              // 'backward': the portal is seen from its back side (it leads into the current
                              // sector)
// LS3DF 0x10044600
void __fastcall ParsePortal(I3D_portal *prev_prt, I3D_portal *prt, bool backward){
   I3D_sector *sct = backward ? prt->sector : prt->connect_sector;
   int num = prt->num_vertices;
                              //projected vertices (x, y on the screen, z = w), twice for the wrap-around
   S_vector proj[PORTAL_MAX_VERTICES * 2];
   const S_vector *v = prt->world_vertices;
   S_vector *p = proj;
   if(prt->clip_flags & PRTCLIP_SOME_BEHIND)
      prt->clip_flags ^= PRTCLIP_SOME_BEHIND;
   prt->clip_flags |= PRTCLIP_ALL_BEHIND;
   while(num){
      --num;
      float w = pViewProjMatrix->m[0][3] * v->x + pViewProjMatrix->m[1][3] * v->y +
         pViewProjMatrix->m[2][3] * v->z + pViewProjMatrix->m[3][3];
      if(w == 0.0f){
                              //a vertex in the camera plane: the whole screen
         prt->clip_min = S_vector(-1.01f, -1.01f, 0.0f);
         prt->clip_max = S_vector(1.01f, 1.01f, 0.0f);
         ParsePortalsInSector(sct, prt);
         return;
      }
      if(w < 0.0f)
         prt->clip_flags |= PRTCLIP_SOME_BEHIND;
      else
      if(prt->clip_flags & PRTCLIP_ALL_BEHIND)
         prt->clip_flags ^= PRTCLIP_ALL_BEHIND;
      float inv_w = 1.0f / w;
      *p = (*v++ * *pViewProjMatrix) * inv_w;
      p->z = w;
      ++p;
   }
   if(prt->clip_flags & PRTCLIP_ALL_BEHIND)
      return;
   if(prt->clip_flags & PRTCLIP_SOME_BEHIND){
                              //some behind: the box of the vertices in front; a side that goes behind the camera
                              // opens the box to the screen border
                              //vertices twice, so a side can be followed over the end
      int i = prt->num_vertices;
      S_vector *src = proj;
      S_vector *dst = proj + i;
      for(; i; i--)
         *dst++ = *src++;
                              //first vertex behind, then first vertex in front after it
      i = prt->num_vertices;
      for(p = proj; i && (--i, p->z > 0.0f); p++);
      if(p->z > 0.0f){
         dbgPrintf("!! ParsePortal ERROR 1 !!");
         prt->clip_min = S_vector(-1.01f, -1.01f, 0.0f);
         prt->clip_max = S_vector(1.01f, 1.01f, 0.0f);
         ParsePortalsInSector(sct, prt);
         return;
      }
      i = prt->num_vertices;
      for(; i && (--i, p->z <= 0.0f); p++);
      if(p->z <= 0.0f){
         dbgPrintf("!! ParsePortal ERROR 2 !!");
         prt->clip_min = S_vector(-1.01f, -1.01f, 0.0f);
         prt->clip_max = S_vector(1.01f, 1.01f, 0.0f);
         ParsePortalsInSector(sct, prt);
         return;
      }
                              //side coming from behind (x, y only)
      S_vector in = *p;
      --p;
      in.x -= p->x;
      in.y -= p->y;
      ++p;
                              //LS3DF compares p with p + n, so this never wraps (original bug, also in LS3D;
                              // harmless: proj holds the vertices twice)
      if(p >= p + prt->num_vertices)
         p -= prt->num_vertices;
      prt->rect_min = *p;
      prt->rect_max = *p;
      while(p->z > 0.0f){
         if(prt->rect_min.x > p->x)
            prt->rect_min.x = p->x;
         if(prt->rect_min.y > p->y)
            prt->rect_min.y = p->y;
         if(prt->rect_max.x < p->x)
            prt->rect_max.x = p->x;
         if(prt->rect_max.y < p->y)
            prt->rect_max.y = p->y;
         ++p;
      }
                              //side going behind
      --p;
      S_vector out = *p;
      ++p;
      out.x -= p->x;
      out.y -= p->y;
      if(in.x >= 0.0f || out.x >= 0.0f)
         prt->rect_max.x = 1.01f;
      if(in.x <= 0.0f || out.x <= 0.0f)
         prt->rect_min.x = -1.01f;
      if(in.y >= 0.0f || out.y >= 0.0f)
         prt->rect_max.y = 1.01f;
      if(in.y <= 0.0f || out.y <= 0.0f)
         prt->rect_min.y = -1.01f;
   }else{
                              //all in front: the box of the projected vertices
      int i = prt->num_vertices - 1;
      p = proj;
      prt->rect_min = *p;
      prt->rect_max = *p;
      ++p;
      if(i){
         float min_x = prt->rect_min.x;
         float max_y = prt->rect_max.y;
         float min_y = prt->rect_min.y;
         float max_x = prt->rect_max.x;
         for(int j = i; j; j--){
            if(min_x > p->x)
               min_x = p->x;
            if(min_y > p->y)
               min_y = p->y;
            if(max_x < p->x)
               max_x = p->x;
            if(max_y < p->y)
               max_y = p->y;
            ++p;
         }
         prt->rect_max.y = max_y;
         prt->rect_min.x = min_x;
         prt->rect_min.y = min_y;
         prt->rect_max.x = max_x;
      }
   }
   if(!prev_prt){
                              //clip to the screen
      prt->clip_min = prt->rect_min;
      prt->clip_max = prt->rect_max;
      if(prt->clip_min.x < -1.01f)
         prt->clip_min.x = -1.01f;
      if(prt->clip_min.x > 1.01f)
         prt->clip_min.x = 1.01f;
      if(prt->clip_min.y < -1.01f)
         prt->clip_min.y = -1.01f;
      if(prt->clip_min.y > 1.01f)
         prt->clip_min.y = 1.01f;
      if(prt->clip_max.x < -1.01f)
         prt->clip_max.x = -1.01f;
      if(prt->clip_max.x > 1.01f)
         prt->clip_max.x = 1.01f;
      if(prt->clip_max.y < -1.01f)
         prt->clip_max.y = -1.01f;
      if(prt->clip_max.y > 1.01f)
         prt->clip_max.y = 1.01f;
      if(prt->clip_min.x == prt->clip_max.x)
         return;
      if(prt->clip_min.y == prt->clip_max.y)
         return;
   }else{
                              //clip to the portal we look through
      if(!(prev_prt->clip_min.x <= prt->rect_max.x))
         return;
      if(!(prev_prt->clip_max.x >= prt->rect_min.x))
         return;
      if(!(prev_prt->clip_min.y <= prt->rect_max.y))
         return;
      if(!(prev_prt->clip_max.y >= prt->rect_min.y))
         return;
      if(prev_prt->clip_min.x > prt->rect_min.x)
         prt->clip_min.x = prev_prt->clip_min.x;
      else
         prt->clip_min.x = prt->rect_min.x;
      if(prev_prt->clip_max.x < prt->rect_max.x)
         prt->clip_max.x = prev_prt->clip_max.x;
      else
         prt->clip_max.x = prt->rect_max.x;
      if(prev_prt->clip_min.y > prt->rect_min.y)
         prt->clip_min.y = prev_prt->clip_min.y;
      else
         prt->clip_min.y = prt->rect_min.y;
      if(prev_prt->clip_max.y < prt->rect_max.y)
         prt->clip_max.y = prev_prt->clip_max.y;
      else
         prt->clip_max.y = prt->rect_max.y;
   }
   ParsePortalsInSector(sct, prt);
}

//----------------------------
                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadPortal5(int a, int b){
   a = LayoutIcfPadPortal5(a, b);
   a = LayoutIcfPadPortal5(a, b);
   a = LayoutIcfPadPortal5(a, b);
   a = LayoutIcfPadPortal5(a, b);
   a = LayoutIcfPadPortal5(a, b);
   a = LayoutIcfPadPortal5(a, b);
   a = LayoutIcfPadPortal5(a, b);
   a = a * b + 3;
   a = a * b + 5;
   a = a * b + 7;
   a = a * b + 9;
   a = a * b + 11;
   a = a * b + 13;
   return a;
}

                              //parse the sector seen through 'prt' (NULL = the camera's sector): cull its
                              // frames, then parse the portals the camera sees from it
// LS3DF 0x10044da0
void __fastcall ParsePortalsInSector(I3D_sector *sct, I3D_portal *prt){
   if(!(sct->frm_flags & FRMF_ON))
      return;
   if(prt){
      if(!(prt->prt_flags & PRTF_ON))
         return;
                              //too far from the camera
      S_vector dir = prt->center - *(const S_vector*)pCurrentCamera->GetMatrix().m[3];
      float dist_sq = dir.Square();
      if(dist_sq > prt->radius * prt->radius + pCurrentCamera->range_f * pCurrentCamera->range_f * 1.2)
         return;
   }
   ctp_far_port = false;
   if(prt){
      if(prt->far_dist > 0.0f){
         S_vector dir = prt->center - *(const S_vector*)pCurrentCamera->GetMatrix().m[3];
         if(dir.Square() / FOVDistCorrection2 > prt->far_dist){
            if(prt->prt_flags & PRTF_0010)
               return;
            ctp_far_port = true;
         }
      }
      prt->prt_flags |= PRTF_VISITED;
                              //a portal into a sector that is being parsed: the sectors between can't use
                              // their occluders
      if(!prt->connect_portal && prt->connect_sector == sct && sect_stack_pos < sector_stack + SECTOR_STACK_SIZE &&
         sect_stack_pos > sector_stack){
         I3D_sector **s = sect_stack_pos;
         do{
            --s;
            if(*s == sct)
               break;
            (*s)->sct_flags |= SCTF_0080;
         }while(s > sector_stack);
      }
   }
   if(sct->sct_flags & SCTF_PARSING)
      return;
   sct->sct_flags |= SCTF_VISIBLE | SCTF_PARSING;
   if(sect_stack_pos < sector_stack + SECTOR_STACK_SIZE)
      *sect_stack_pos++ = sct;
   else
      sector_stack_over = true;
   if(!(sct->sct_flags & SCTF_FIRST_PASS)){
      sct->next_visible = NULL;
      CullThruPortal_First(sct, prt, CTP_MODE_NORMAL);
      OCCL_PrepareSector2(sct);
   }else{
      prt_sector = sct;
      CullThruPortal(sct, prt, CTP_MODE_NORMAL);
   }
                              //the portals the camera looks through: the sector's portals from the front, the
                              // other sectors' portals into this one from the back
   S_vector cam_pos = *(const S_vector*)pCurrentCamera->GetMatrix().m[3];
   I3D_portal **pp = sct->portals.begin();
   int i;
   for(i = sct->portals.size(); i; i--, pp++){
      I3D_portal *p = *pp;
      if(cam_pos.Dot(p->plane.normal) + p->plane.d > 0.0f && !(p->prt_flags & PRTF_OCCLUDED))
         ParsePortal(prt, p, false);
   }
   pp = sct->connected_portals.begin();
   for(i = sct->connected_portals.size(); i; i--, pp++){
      I3D_portal *p = *pp;
      if(!p->connect_portal && cam_pos.Dot(p->plane.normal) + p->plane.d < 0.0f && !(p->prt_flags & PRTF_OCCLUDED))
         ParsePortal(prt, p, true);
   }
   --sect_stack_pos;
   sct->sct_flags ^= SCTF_PARSING;
}

//----------------------------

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
            float min_x = vp->x, min_y = vp->y, min_z = vp->z;
            float max_x = vp->x, max_y = vp->y, max_z = vp->z;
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

            i = prt1->num_vertices;
            vp = prt1->world_vertices;
            S_vector center1(0.0f, 0.0f, 0.0f);
            for(; i; i--, vp++){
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
            if(!(fabs(center1.x - center.x) <= (max_x - min_x) * .1 &&
               fabs(center1.y - center.y) <= (max_y - min_y) * .1 &&
               fabs(center1.z - center.z) <= (max_z - min_z) * .1)){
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
                              //parse the sectors from 'sct' (LS3D name; inline in LS3DF)
inline void __fastcall ParsePortalsInSector_Begin(I3D_sector *sct){
   sector_stack_over = false;
   sect_stack_pos = sector_stack;
   ParsePortalsInSector(sct, NULL);
}

//----------------------------

// LS3DF 0x10045700
void __fastcall ProcessPortals(I3D_scene *scn){
   if(!scn)
      return;
   if(scn->sector_version != sectorVersion){
      scn->sector_version = sectorVersion;
      scn->MakeReadySectors();
   }
   if(scn->portal_version != portalVersion){
      scn->portal_version = portalVersion;
      UpdatePortalInterconnection(scn);
      I3D_portal *prt = scn->portal_ring;
      if(prt){
         do{
            if(prt->prt_flags & PRTF_DIVIDES_SECTOR){
               dbgPrintf("!! Portal divides sector (portal in sector \"%s\" to sector \"%s\" - autorepair CAN'T be used )",
                  prt->sector->GetName(), prt->connect_sector->GetName());
            }
            prt = prt->ring_prev;
         }while(prt != scn->portal_ring);
      }
   }
   OCCL_UpdateOcclLists(scn);
   I3D_sector *cam_sct = pCurrentCamera->curr_sector;
   if(!cam_sct)
      return;
                              //LS3DF starts at the second portal of the ring: the first one is not reset
                              // (original bug, also in LS3D)
   I3D_portal *prt = scn->portal_ring;
   if(prt && (prt = prt->ring_prev) != scn->portal_ring){
      do{
         prt->clip_flags = 0;
         prt->prt_flags &= ~PRTF_VISITED;
         prt = prt->ring_prev;
      }while(prt != scn->portal_ring);
   }
   I3D_sector *sct = scn->first_sector;
   for(int i = scn->num_sectors; i; i--){
      sct->sct_flags &= ~(SCTF_VISIBLE | SCTF_FIRST_PASS | SCTF_0080);
      sct = sct->next_sector;
   }
   scn->primary_sector->next_visible = NULL;
   scn->extra_sectors[0]->next_visible = NULL;
   scn->extra_sectors[1]->next_visible = NULL;
   scn->extra_sectors[2]->next_visible = NULL;
   scn->primary_sector->sct_flags &= ~(SCTF_VISIBLE | SCTF_FIRST_PASS | SCTF_0080);
   ParsePortalsInSector_Begin(cam_sct);
                              //the extra sectors are seen without portals
   scn->extra_sectors[0]->sct_flags &= ~(SCTF_VISIBLE | SCTF_FIRST_PASS | SCTF_0080);
   CullThruPortal_First(scn->extra_sectors[0], NULL, CTP_MODE_BACKDROP);
   scn->extra_sectors[1]->sct_flags &= ~(SCTF_VISIBLE | SCTF_FIRST_PASS | SCTF_0080);
   CullThruPortal_First(scn->extra_sectors[1], NULL, CTP_MODE_NORMAL);
   scn->extra_sectors[2]->sct_flags &= ~(SCTF_VISIBLE | SCTF_FIRST_PASS | SCTF_0080);
   CullThruPortal_First(scn->extra_sectors[2], NULL, CTP_MODE_NEAR);
}

//----------------------------

// LS3DF 0x100458f0
void I3D_portal::LoadImage(){
   num_vertices = 0;
   dtaRead(LoadImageHandle, &num_vertices, 1);
   dtaRead(LoadImageHandle, &prt_flags, num_vertices * sizeof(S_vector) + 0x1c);
}

//----------------------------
