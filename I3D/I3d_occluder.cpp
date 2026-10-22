#include <string.h>
#include "I3D\I3d_occluder.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_portal.h"
#include "I3D\I3d_driver.h"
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
                              //initial value of I3D_occluder::sphere_pos (name not known)
static S_vector occl_init_vector(0.0f, 0.0f, 0.0f);   //LS3DF 0x101b43b0
static I3D_sector *uol_sector;   //LS3DF 0x101b43bc
static I3D_occluder *uol_last;   //LS3DF 0x101b43c8

//----------------------------

// LS3DF 0x1003a430
I3D_occluder::I3D_occluder(){
   frm_flags |= FRMF_08000000;
   num_edge_planes = 0;
   num_front_planes = 0;
   occ_flags = 0;
   ring_prev = NULL;
   ring_next = NULL;
   num_vertices = 0;
   num_faces = 0;
   next_in_sector = NULL;
   sector = NULL;
   face_info = NULL;
   world_vertices = NULL;
   vertices = NULL;
   faces = NULL;
   neighbour_sides = NULL;
   neighbour_faces = NULL;
   face_planes = NULL;
   scene = NULL;
   frm_flags |= 0x00100000;   //meaning not known
   type = FRAME_OCCLUDER;
   sphere_pos = occl_init_vector;
   sphere_radius = 0;
   sphere_radius_2 = 0;
   distance = 0;
}

//----------------------------

// LS3DF 0x1003a520
I3D_occluder::~I3D_occluder(){
   if(face_info)
      delete[] face_info;
   if(world_vertices)
      delete[] world_vertices;
   if(vertices)
      delete[] vertices;
   if(faces)
      delete[] faces;
   if(neighbour_sides)
      delete[] neighbour_sides;
   if(neighbour_faces)
      delete[] neighbour_faces;
   if(face_planes)
      delete[] face_planes;
   if(sector){
      sector->bound_occluder = NULL;
      sector = NULL;
   }
   AddToRemoveFromSceneRing(NULL);
                              //Build sets the radius to 1
   if(sphere_radius == 0.0f)
      dbgPrintf("!! Destructed occluder was not Builded!!! (this:0x%x  %s)", this, GetName());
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

                              //not 100%: the last call reads flags into edx, LS3DF into eax (fuzzer: no better
                              // variant)
// LS3DF 0x1003a770
LS3D_RESULT I3D_occluder::LinkTo(I3D_frame *frm, unsigned int flags){
   if(frm == parent)
      return I3D_OK;
   AddToRemoveFromSceneRing(NULL);
   if(frm){
      I3D_scene *scn;
      I3D_frame *frm_owner = frm->owner;
      if(frm_owner && frm_owner->type == FRAME_SCENE)
         scn = (I3D_scene*)frm_owner;
      else{
                              //take the scene of the first sector up the tree; no sector: link only
         I3D_frame *frm_up = frm;
         while(frm_up && frm_up->type != FRAME_SECTOR)
            frm_up = frm_up->parent;
         if(!frm_up)
            return I3D_frame::LinkTo(frm, flags);
         scn = ((I3D_sector*)frm_up)->scene;
      }
      if(scn)
         AddToRemoveFromSceneRing(scn);
   }
   return I3D_frame::LinkTo(frm, flags);
}

//----------------------------

                              //not 100%: inline budget: LS3DF inlines Normalize and Dot of ComputePlane and
                              // calls the two operator- of GetNormal; we call all four (same logic)
// LS3DF 0x1003a800
void I3D_occluder::UpdateV(){
   int num_verts = num_vertices;
   if(!num_verts)
      return;
                              //vertices to world space
   const S_vector *vert = vertices;
   S_vector *world_vert = world_vertices;
   const S_matrix &m = GetMatrix();
   int i;
   for(i = num_verts; i; i--)
      *world_vert++ = *vert++ * m;
                              //face planes
   const unsigned short *face = faces;
   S_plane *plane = face_planes;
   for(int j = num_faces; j; j--, face += 3, plane++){
      S_plane face_plane;
      face_plane.ComputePlane(world_vertices[face[0]], world_vertices[face[1]], world_vertices[face[2]]);
      *plane = face_plane;
   }
                              //bounding sphere around the box of the world vertices
   world_vert = world_vertices;
   S_vector min = *world_vert, max = *world_vert;
   for(i = num_vertices; --i; ){
      ++world_vert;
      if(world_vert->x < min.x) min.x = world_vert->x;
      if(world_vert->y < min.y) min.y = world_vert->y;
      if(world_vert->z < min.z) min.z = world_vert->z;
      if(world_vert->x > max.x) max.x = world_vert->x;
      if(world_vert->y > max.y) max.y = world_vert->y;
      if(world_vert->z > max.z) max.z = world_vert->z;
   }
   sphere_pos = (max + min) * .5f;
   S_vector half_size = (max - min) * .5f;
   sphere_radius = (float)sqrt(half_size.Square());
   sphere_radius_2 = sphere_radius * sphere_radius;
}

//----------------------------

                              //not 100%: LS3DF saves ebx, esi, edi before the NULL check, we save ebx and edi
                              // after it
// LS3DF 0x1003ac00
LS3D_RESULT I3D_occluder::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   LS3D_RESULT ir = I3D_frame::Duplicate(src);
   const I3D_occluder *occ = (I3D_occluder*)src;
   if(occ->type == FRAME_OCCLUDER)
      Build(occ->vertices, occ->num_vertices, occ->faces, occ->num_faces, sizeof(S_vector));
   return ir;
}

//----------------------------

// LS3DF 0x1003ac60
LS3D_RESULT I3D_occluder::Build(const S_vector *verts, unsigned int num_verts, const unsigned short *src_faces,
   unsigned int num_src_faces, unsigned int vertex_stride){

   if(vertices)
      delete[] vertices;
   if(world_vertices)
      delete[] world_vertices;
   if(faces)
      delete[] faces;
   vertices = new S_vector[num_verts];
   world_vertices = new S_vector[num_verts];
   faces = new unsigned short[num_src_faces * 3];
   if(!vertices || !world_vertices || !faces){
      dbgPrintf("!! Out of memory !!    i3d_occluder::Build [1]");
      return I3DERR_OUTOFMEM;
   }
   const char *src_vert = (const char*)verts;
   num_vertices = num_verts;
   for(unsigned int i = 0; i < num_verts; i++){
      vertices[i] = *(const S_vector*)src_vert;
      src_vert += vertex_stride;
   }
   num_faces = num_src_faces;
   memcpy(faces, src_faces, num_src_faces * 3 * sizeof(unsigned short));
   return Build();
}

//----------------------------

                              //not 100%: other stack layout (LS3DF's frame is 8 bytes bigger) and register use
// LS3DF 0x1003ad90
LS3D_RESULT I3D_occluder::Build(){
   XSBTree<TRISIDE2> sides(num_faces * 3);
   neighbour_faces = new unsigned short[num_faces * 3];
   neighbour_sides = new unsigned char[num_faces * 3];
   face_planes = new S_plane[num_faces];
   face_info = new unsigned short[num_faces];
   if(!sides.IsValid() || !neighbour_faces || !neighbour_sides || !face_planes || !face_info){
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
   memset(face_info, 0, num_faces * sizeof(unsigned short));
   sphere_radius = 1.0f;
   return I3D_OK;
}

//----------------------------

                              //meaning of the frame flag not known (UpdateShadow wants it set)

                              //plane through the camera and the side of the current face from vertex 'a'
                              // to vertex 'b' (macro: LS3DF has the code three times)
#define EDGE_PLANE(side, a, b) \
   if(!((face_info[neighbour[side]] & OCCFACE_FRONT))){ \
      const S_vector &va = world_vertices[face[a]]; \
      S_vector vb = world_vertices[face[b]]; \
      S_vector en; \
      en.GetNormal(cam_pos, vb, va); \
      en.Normalize(); \
      edge_ptr->nx = en.x; \
      edge_ptr->ny = en.y; \
      edge_ptr->nz = en.z; \
      edge_ptr->d = -(en.x * cam_pos.x + en.y * cam_pos.y + en.z * cam_pos.z); \
      edge_ptr++; \
      ++num_edge_planes; \
      float dist = vb.x * view_plane.nx + vb.y * view_plane.ny + vb.z * view_plane.nz + view_plane.d; \
      if(dist > 0.0f) \
         view_plane.d -= dist; \
   }

                              //not 100%: block layout and register use differ (ours is 223 bytes shorter); the
                              // logic is the same
// LS3DF 0x1003b130
void I3D_occluder::UpdateShadow(){
   occ_flags &= ~(OCCF_ACTIVE | OCCF_PORTAL_SPLIT);
   if(!num_vertices)
      return;
   if(!scene){
                              //find the sector the occluder is in
      for(I3D_frame *frm = parent; frm; frm = frm->parent){
         if(frm->type == FRAME_SECTOR){
            I3D_scene *sct_scene = ((I3D_sector*)frm)->scene;
            if(sct_scene){
               AddToRemoveFromSceneRing(sct_scene);
               return;
            }
            break;
         }
      }
      dbgPrintf("!! Occluder not in scene  i3d_occluder::UpdateShadow() this:0x%x  %s", this, GetName());
      return;
   }
   if(!(frm_flags & FRMF_IN_VIEW) || !(frm_flags & FRMF_ON))
      return;
   if(parent && !(parent->frm_flags & FRMF_ON))
      return;
                              //find the faces that face the camera
   unsigned short *fi = face_info;
   const S_plane_values *fp = (const S_plane_values*)face_planes;
   for(int i = num_faces; i; i--, fi++){
      const S_plane_values &pl = *fp++;
      I3D_frame *cam = pCurrentCamera;
      if(!(cam->frm_flags & FRMF_WMAT_VALID))
         cam->UpdateWMatrixProc();
      if(cam->matrix.m[3][0] * pl.nx + pl.ny * cam->matrix.m[3][1] + pl.nz * cam->matrix.m[3][2] + pl.d > 0.0f)
         *fi |= OCCFACE_FRONT;
      else
         *fi &= ~OCCFACE_FRONT;
   }
   const unsigned short *neighbour = neighbour_faces;
   num_edge_planes = 0;
   num_front_planes = 0;
   S_plane_values *front_ptr = front_planes;
   S_plane_values *edge_ptr = edge_planes;
   const S_matrix &cam_mat = pCurrentCamera->GetMatrix();
   const S_vector &cam_pos = *(const S_vector*)cam_mat.m[3];
   S_vector view_dir = *(const S_vector*)pCurrentCamera->GetMatrix().m[2];
   view_dir.Normalize();
   view_plane.nx = view_dir.x;
   view_plane.ny = view_dir.y;
   view_plane.nz = view_dir.z;
   view_plane.d = 0.0f;
   view_plane.d = -(view_plane.nx * pCurrentCamera->GetMatrix().m[3][0] +
      view_plane.ny * pCurrentCamera->GetMatrix().m[3][1] +
      view_plane.nz * pCurrentCamera->GetMatrix().m[3][2] + view_plane.d);
   const unsigned short *face = faces;
   for(int fn = 0; fn < (int)num_faces; fn++, neighbour += 3, face += 3){
      if((face_info[fn] & OCCFACE_FRONT)){
                              //plane of the face
         const S_vector &v0 = world_vertices[face[0]];
         const S_vector &v1 = world_vertices[face[1]];
         const S_vector &v2 = world_vertices[face[2]];
         S_vector n;
         n.GetNormal(v1, v0, v2);
         n.Normalize();
         front_ptr->nx = n.x;
         front_ptr->ny = n.y;
         front_ptr->nz = n.z;
         front_ptr->d = -(n.x * v1.x + n.z * v1.z + n.y * v1.y);
         front_ptr++;
         ++num_front_planes;
                              //planes through the camera and the sides of the face that have no front
                              // facing neighbour; the view plane must be behind the side
         EDGE_PLANE(0, 0, 1)
         EDGE_PLANE(1, 1, 2)
         EDGE_PLANE(2, 2, 0)
      }
      if((int)num_edge_planes > 0x20)
         return;
      if((int)num_front_planes > 0x20)
         return;
   }
   if(num_edge_planes)
      occ_flags |= OCCF_ACTIVE;
}

#undef EDGE_PLANE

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
                              //render state: use the occluders (name from Insanity3D's RS_USE_OCCLUSION; value
                              // from LS3DF)
#define RS_USE_OCCLUSION      39

extern unsigned int RenderNumber;   //render.cpp
                              //sector whose occluders HideFrames uses (name is a guess)
static I3D_sector *occl_sector;  //LS3DF 0x101b43c0

//----------------------------
                              //clear OCCF_ACTIVE of the sector's occluders that are hidden by a nearer one (names
                              // of this and HideFrames are ours: LS3D has them only inline, in
                              // ProcessOccludersInSector)
// LS3DF 0x1003c2e0
inline void __fastcall HideOccluders(I3D_sector *sct){
   float last_dist = 0.0f;
   for(;;){
                              //the nearest active occluder after the last one
      I3D_occluder *nearest = NULL;
      float nearest_dist = 1e12f;
      I3D_occluder *occ;
      for(occ = sct->first_occluder; occ; occ = occ->next_in_sector){
         if((occ->occ_flags & OCCF_ACTIVE) && occ->distance > last_dist && occ->distance < nearest_dist){
            nearest_dist = occ->distance;
            nearest = occ;
         }
      }
      if(!nearest)
         return;
      last_dist = nearest_dist;
                              //the farther ones that it hides: their sphere is behind all edge planes and, near
                              // the view plane, behind all front planes
      for(occ = sct->first_occluder; occ; occ = occ->next_in_sector){
         if(!(occ->occ_flags & OCCF_ACTIVE) || !(occ->distance > last_dist))
            continue;
         S_vector pos = occ->sphere_pos;
         const S_plane_values *pl;
         int i;
         if(!(pos.x * nearest->view_plane.nx + pos.y * nearest->view_plane.ny + pos.z * nearest->view_plane.nz +
            nearest->view_plane.d > occ->sphere_radius)){
            pl = nearest->front_planes;
            for(i = nearest->num_front_planes; i--; pl++){
               if(pos.x * pl->nx + pos.y * pl->ny + pos.z * pl->nz + pl->d < occ->sphere_radius)
                  goto next;
            }
         }
         pl = nearest->edge_planes;
         for(i = nearest->num_edge_planes; i--; pl++){
            if(pos.x * pl->nx + pos.y * pl->ny + pos.z * pl->nz + pl->d < occ->sphere_radius)
               goto next;
         }
         occ->occ_flags &= ~OCCF_ACTIVE;
next:;
      }
   }
}

//----------------------------
                              //mark the frames of the list from 'frm_list' (linked by next_visible) that an
                              // occluder of occl_sector hides as not rendered in this frame
// LS3DF 0x1003c480
inline void __fastcall HideFrames(I3D_frame *frm_list){
   if(!occl_sector->first_occluder)
      return;
   for(I3D_frame *frm = frm_list; frm; frm = frm->next_visible){
      unsigned int prev_render_number = RenderNumber - 1;
      if(frm->last_render != RenderNumber)
         continue;
      bool visible = true;
      for(I3D_occluder *occ = occl_sector->first_occluder; occ && visible; occ = occ->next_in_sector){
         if((occ->occ_flags & OCCF_ACTIVE) != OCCF_ACTIVE)
            continue;
                              //hidden if the bounding sphere is behind all edge planes and, near the view
                              // plane, behind all front planes
         if(!(frm->frm_flags & FRMF_HR_BOUND_VALID_W))
            frm->UpdateHRBoundVolW();
         S_vector pos = frm->hr_bound_w.bsphere.pos;
         float radius = frm->hr_bound_w.bsphere.radius;
         const S_plane_values *pl;
         int i;
         if(!(pos.x * occ->view_plane.nx + pos.y * occ->view_plane.ny + pos.z * occ->view_plane.nz +
            occ->view_plane.d > radius)){
            pl = occ->front_planes;
            for(i = occ->num_front_planes; i--; pl++){
               if(pos.x * pl->nx + pos.y * pl->ny + pos.z * pl->nz + pl->d < radius)
                  goto next;
            }
         }
         visible = false;
         pl = occ->edge_planes;
         for(i = occ->num_edge_planes; i--; pl++){
            if(pos.x * pl->nx + pos.y * pl->ny + pos.z * pl->nz + pl->d < radius){
               visible = true;
               break;
            }
         }
         continue;
next:
         visible = true;
      }
      if(!visible)
         frm->last_render = prev_render_number;
   }
}

//----------------------------
                              //use the sector's occluders: drop the ones of SCTF_0080 sectors and the hidden ones,
                              // then hide the frames (LS3D name; inline: ProcessOccluders inlines it, LS3DF has
                              // no copy)
inline void __fastcall ProcessOccludersInSector(I3D_sector *sct){
   for(I3D_occluder *occ = sct->first_occluder; occ; occ = occ->next_in_sector){
      if(occ->sector && (occ->sector->sct_flags & SCTF_0080))
         occ->occ_flags &= ~OCCF_ACTIVE;
   }
   HideOccluders(sct);
   occl_sector = sct;
   HideFrames(sct);
}

//----------------------------

                              //not 100%: inline budget; LS3DF inlines HideOccluders for the primary sector but
                              // calls HideFrames there (tail jump), we inline both; the logic is the same
// LS3DF 0x1003c070
void __fastcall ProcessOccluders(I3D_scene *scn){
   if(!renderState[RS_USE_OCCLUSION] || !scn)
      return;
   I3D_sector *sct = scn->first_sector;
   for(int i = scn->num_sectors; i; i--, sct = sct->next_sector){
      if((sct->sct_flags & SCTF_VISIBLE) && sct->first_occluder)
         ProcessOccludersInSector(sct);
   }
   sct = scn->primary_sector;
   if(!(sct->sct_flags & SCTF_VISIBLE))
      return;
   for(I3D_occluder *occ = sct->first_occluder; occ; occ = occ->next_in_sector){
      if(occ->sector && (occ->sector->sct_flags & SCTF_0080))
         occ->occ_flags &= ~OCCF_ACTIVE;
   }
   HideOccluders(sct);
   occl_sector = sct;
   HideFrames(sct);
}

//----------------------------
                              //true if the occluder hides all world vertices of the portal (name is ours)
inline bool IsPortalHidden(const I3D_occluder *occ, const I3D_portal *prt){
   const S_vector *v = prt->world_vertices;
   for(int i = prt->num_vertices; i--; v++){
      if(v->z * occ->view_plane.nz + v->y * occ->view_plane.ny + occ->view_plane.nx * v->x +
         occ->view_plane.d < .01)
         return false;
      const S_plane_values *pl = occ->edge_planes;
      for(int j = occ->num_edge_planes; j--; pl++){
         if(pl->nx * v->x + pl->nz * v->z + pl->ny * v->y + pl->d < 0.0f)
            return false;
      }
   }
   return true;
}

//----------------------------

                              //not 100%: register use (LS3DF keeps sct in ebp, we in edi) and the operand order
                              // of some dot products in IsPortalHidden; the logic is the same
// LS3DF 0x1003c610
void __fastcall OCCL_PrepareSector2(I3D_sector *sct){
   I3D_occluder *occ;
   for(occ = sct->first_occluder; occ; occ = occ->next_in_sector)
      occ->UpdateShadow();
   S_vector cam_pos = *(const S_vector*)pCurrentCamera->GetMatrix().m[3];
                              //occluders whose sector's portals have the camera on both sides
   for(occ = sct->first_occluder; occ; occ = occ->next_in_sector){
      I3D_sector *occ_sct = occ->sector;
      if(!occ_sct)
         continue;
      I3D_portal **prt = occ_sct->portals.begin();
      bool in_front = false, behind = false;
      for(int i = occ_sct->portals.size(); i; i--, prt++){
         const S_plane &pl = (*prt)->plane;
         if(pl.normal.Dot(cam_pos) + pl.d < 0.0f)
            behind = true;
         else
            in_front = true;
      }
      if(in_front && behind)
         occ->occ_flags |= OCCF_PORTAL_SPLIT;
   }
                              //the sector's portals that the camera looks through, hidden by an occluder
   I3D_portal **prt = sct->portals.begin();
   int i;
   for(i = sct->portals.size(); i; i--, prt++){
      I3D_portal *p = *prt;
      if(!(p->plane.normal.Dot(cam_pos) + p->plane.d > 0.0f))
         continue;
      p->prt_flags &= ~PRTF_OCCLUDED;
      for(occ = sct->first_occluder; occ; occ = occ->next_in_sector){
         if((occ->occ_flags & OCCF_ACTIVE) && !(occ->occ_flags & OCCF_PORTAL_SPLIT) && IsPortalHidden(occ, p)){
            p->prt_flags |= PRTF_OCCLUDED;
            break;
         }
      }
   }
                              //the same for the portals of other sectors leading into this one, seen from behind
   prt = sct->connected_portals.begin();
   for(i = sct->connected_portals.size(); i; i--, prt++){
      I3D_portal *p = *prt;
      if(!(p->plane.normal.Dot(cam_pos) + p->plane.d < 0.0f))
         continue;
      p->prt_flags &= ~PRTF_OCCLUDED;
      if(p->connect_portal)
         continue;
      for(occ = sct->first_occluder; occ; occ = occ->next_in_sector){
         if((occ->occ_flags & OCCF_ACTIVE) && !(occ->occ_flags & OCCF_PORTAL_SPLIT) && IsPortalHidden(occ, p)){
            p->prt_flags |= PRTF_OCCLUDED;
            break;
         }
      }
   }
}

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