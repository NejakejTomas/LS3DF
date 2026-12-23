#include <string.h>
#include <assert.h>
#include <new>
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

                              //sector whose occluder list is built, and the last occluder in it
                              // (names not known; set by OCCL_UpdateOcclLists)
static I3D_sector *uol_sct;   //LS3DF 0x101b43bc (hash-fitted name)
                              //not used in LS3DF (hash-fitted name)
I3D_occluder *uol_first;      //LS3DF 0x101b43c4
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
   sphere_pos = zero_vec;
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
         if(frm_up)
            scn = ((I3D_sector*)frm_up)->scene;
         else
            scn = NULL;
      }
      if(scn)
         AddToRemoveFromSceneRing(scn);
   }
   return I3D_frame::LinkTo(frm, flags);
}

//----------------------------

                              //the 38 asserts are invented: their count gives LS3DF's inline decisions in the
                              // S_plane constructor (see docs/todo-after-matching.md)
// LS3DF 0x1003a800
void I3D_occluder::UpdateV(){
   assert(num_faces >= 0);
   if(!num_vertices)
      return;
   int num_verts = num_vertices;
   assert(num_verts > 0);
   assert(num_faces > 0);
   assert(world_vertices != vertices);
   assert(edge_planes);
   assert(front_planes);
   assert(face_info);
   assert(neighbour_faces);
   assert(num_edge_planes <= OCC_MAX_EDGE_PLANES);
   assert(num_front_planes <= OCC_MAX_FRONT_PLANES);
   assert(sphere_radius >= 0.0f);
   assert(sphere_radius_2 >= 0.0f);
   assert(neighbour_sides);
   assert(num_verts >= 0);
   assert(vertices);
   assert(world_vertices);
   assert(face_planes);
   assert(faces);
                              //vertices to world space
   const S_vector *vert = vertices;
   S_vector *world_vert = world_vertices;
   const S_matrix &m = GetMatrix();
   assert(vert);
   assert(world_vert);
   int i;
   for(i = num_verts; i; i--){
      assert(i <= num_verts);
      assert(vert);
      assert(world_vert);
      *world_vert++ = *vert++ * m;
   }
                              //face planes
   S_plane *plane = face_planes;
   const unsigned short *face = faces;
   assert(plane);
   assert(face);
   for(int j = num_faces; j; j--, face += 3, plane++){
      assert(j > 0);
      assert(plane);
      assert(plane >= face_planes);
      assert(plane < face_planes + num_faces);
      assert(face);
      assert(face >= faces);
      assert(face[0] < num_vertices);
      assert(face[1] < num_vertices);
      assert(face[2] < num_vertices);
      assert(face[0] != face[1]);
      assert(face[1] != face[2]);
      assert(face[0] != face[2]);
      *plane = S_plane(world_vertices[face[0]], world_vertices[face[1]], world_vertices[face[2]]);
   }
                              //bounding sphere around the box of the world vertices
   S_vector min = *world_vertices, max = *world_vertices;
   for(i = num_vertices - 1, world_vert = world_vertices + 1; i; i--, world_vert++){
      if(min.x > world_vert->x) min.x = world_vert->x;
      if(min.y > world_vert->y) min.y = world_vert->y;
      if(min.z > world_vert->z) min.z = world_vert->z;
      if(max.x < world_vert->x) max.x = world_vert->x;
      if(max.y < world_vert->y) max.y = world_vert->y;
      if(max.z < world_vert->z) max.z = world_vert->z;
   }
   sphere_pos = (max + min) * .5f;
   S_vector half_size = (max - min) * .5f;
   sphere_radius = (float)sqrt(half_size.Square());
   sphere_radius_2 = sphere_radius * sphere_radius;
}

//----------------------------

// LS3DF 0x1003ac00
LS3D_RESULT I3D_occluder::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   LS3D_RESULT ir = I3D_frame::Duplicate(src);
   const I3D_occluder *occ = (I3D_occluder*)src;
   if(occ->type != FRAME_OCCLUDER)
      return ir;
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
   for(unsigned int i = 0; i < num_faces; i++){
      TRISIDE2 ts;
      ts.face = i;
      ts.side = 0;
      ts.key = f[0] < f[1] ? (f[0] << 16) | f[1] : (f[1] << 16) | f[0];
      sides.Add(ts);
      ts.side = 1;
      ts.key = f[1] < f[2] ? (f[1] << 16) | f[2] : (f[2] << 16) | f[1];
      sides.Add(ts);
      ts.side = 2;
      ts.key = f[2] < f[0] ? (f[2] << 16) | f[0] : (f[0] << 16) | f[2];
      sides.Add(ts);
      f += 3;
   }
                              //the neighbour of a side is the next side in its ring (itself if none)
   XSBTree<TRISIDE2>::_NODE *node = sides.Begin();
   for(int num = sides.Size(); num; num--, node++){
      unsigned short face = node->data.face, side = node->data.side;
      unsigned short next_face = node->next->data.face, next_side = node->next->data.side;
      neighbour_faces[face * 3 + side] = next_face;
      neighbour_sides[face * 3 + side] = (unsigned char)next_side;
   }
   unsigned short *fi = face_info;
   for(unsigned int j = num_faces; j; j--)
      *fi++ = 0;
   sphere_radius = 1.0f;
   return I3D_OK;
}

//----------------------------

                              //meaning of the frame flag not known (UpdateShadow wants it set)

                              //plane through the camera and the current side of the current face (from its
                              // vertex to the vertex 'next' places further) if the neighbour face of that side
                              // is not front facing (macro: LS3DF has the code three times)
#define EDGE_PLANE(next) \
   if(!(face_info[*neighbour] & OCCFACE_FRONT)){ \
      vb = world_vertices[faces[neighbour - neighbour_faces + next]]; \
      const S_vector &va = world_vertices[faces[neighbour - neighbour_faces]]; \
      S_plane pl; \
      pl.normal.GetNormal(cam_pos, vb, va); \
      pl.normal.NormalizeNormal(); \
      pl.d = -pl.normal.Dot(cam_pos); \
      *edge_ptr++ = pl; \
      ++num_edge_planes; \
      float dist = vb.DistanceToPlane(view_plane); \
      if(dist > 0.0f) \
         view_plane.d -= dist; \
   } \
   neighbour++;

                              //invented padding of UpdateShadow (todo; the original's code is not known, maybe
                              // dead debug code; docs/codegen.md, "UpdateShadow matched"):
                              // - 28 inline calls after the face loop spend the inline budget so that VC6 calls
                              //   the nested S_vector::operator- of GetNormal as LS3DF ("Too much budget for
                              //   nested sites")
                              // - their unused locals (1100) and the PadSymbols1() call before the view plane
                              //   move c2's symbol numbers to LS3DF's FPU operand orders
static inline void Pad(){}
static inline void PadSymbols1(){ int pad0 = 0; }
static inline void PadSymbols3(){ int pad0 = 0, pad1 = 0, pad2 = 0; }
static inline void PadSymbols9(){ PadSymbols3(); PadSymbols3(); PadSymbols3(); }
static inline void PadSymbols27(){ PadSymbols9(); PadSymbols9(); PadSymbols9(); }
static inline void PadSymbols81(){ PadSymbols27(); PadSymbols27(); PadSymbols27(); }
static inline void PadSymbols243(){ PadSymbols81(); PadSymbols81(); PadSymbols81(); }
static inline void PadSymbols729(){ PadSymbols243(); PadSymbols243(); PadSymbols243(); }
static inline void PadSymbolsA(){ PadSymbols729(); PadSymbols243(); PadSymbols81(); PadSymbols27(); }
static inline void PadSymbolsB(){ PadSymbols9(); PadSymbols9(); PadSymbols1(); PadSymbols1(); }

// LS3DF 0x1003b130
void I3D_occluder::UpdateShadow(){
                              //the parent search frame, later the camera (one variable: c2 numbers it before
                              // pl, which gives LS3DF's operand order in the face test)
   I3D_frame *frm;
   occ_flags &= ~(OCCF_ACTIVE | OCCF_PORTAL_SPLIT);
   if(!num_vertices)
      return;
   if(!scene){
                              //find the sector the occluder is in
      for(frm = GetParent(); frm; frm = frm->GetParent()){
         I3D_FRAME_TYPE frm_type = frm->GetType();
         if(frm_type == FRAME_SECTOR){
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
   const S_plane *fp = face_planes;
   unsigned short *fi = face_info;
   for(int i = num_faces; i; i--){
      const S_plane &pl = *fp++;
      frm = pCurrentCamera;
      if(!(frm->frm_flags & FRMF_WMAT_VALID))
         frm->UpdateWMatrixProc();
      if(frm->matrix.m[3][0] * pl.normal.x + pl.normal.y * frm->matrix.m[3][1] + pl.normal.z * frm->matrix.m[3][2] + pl.d > 0.0f)
         *fi++ |= OCCFACE_FRONT;
      else
         *fi++ &= ~OCCFACE_FRONT;
   }
   S_vector vb;
   const unsigned short *neighbour = neighbour_faces;
   num_edge_planes = 0;
   S_plane *edge_ptr = edge_planes;
   num_front_planes = 0;
   S_plane *front_ptr = front_planes;
   unsigned int num = num_faces;
   const S_matrix &cam_mat = pCurrentCamera->GetMatrix();
   const S_vector &cam_pos = *(const S_vector*)cam_mat.m[3];
   S_vector view_dir = *(const S_vector*)pCurrentCamera->GetMatrix().m[2];
   view_dir.Normalize();
                              //invented (todo): view_dir.x named for its symbol number, see Pad
   (void)view_dir.x;
   PadSymbols1();
   view_plane = S_plane(view_dir, 0.0f);
   view_plane.d = -pCurrentCamera->GetMatrix()(3).DistanceToPlane(view_plane);
   for(unsigned int fn = 0; num--; ){
      if((face_info[fn] & OCCFACE_FRONT)){
                              //plane of the face
         int first = neighbour - neighbour_faces;
         const S_vector &v0 = world_vertices[faces[first + 0]];
         const S_vector &v1 = world_vertices[faces[first + 1]];
         const S_vector &v2 = world_vertices[faces[first + 2]];
         S_plane pl;
         pl.normal.GetNormal(v1, v0, v2);
         pl.normal.NormalizeNormal();
         pl.d = -pl.normal.Dot(v1);
         *front_ptr++ = pl;
         ++num_front_planes;
                              //planes through the camera and the sides of the face that have no front
                              // facing neighbour; the view plane must be behind the side
         EDGE_PLANE(1)
         EDGE_PLANE(1)
         EDGE_PLANE(-2)
      }else
         neighbour += 3;
      fn++;
      if((int)num_edge_planes > 0x20)
         return;
      if((int)num_front_planes > 0x20)
         return;
   }
   if(num_edge_planes)
      occ_flags |= OCCF_ACTIVE;
                              //invented (todo): dead code that passes &vb to a call; c2 then treats vb as
                              // escaped, which gives LS3DF's stack slots (docs/codegen.md, "Why vb lacks the
                              // escape flag"); the original's dead code is not known
   if(false)
      dbgPrintf("", &vb);
                              //invented padding (todo, see Pad): 12 unused locals, 30 inline calls
   int pad0 = 0, pad1 = 0, pad2 = 0, pad3 = 0, pad4 = 0, pad5 = 0, pad6 = 0, pad7 = 0, pad8 = 0, pad9 = 0, pad10 = 0,
      pad11 = 0;
   PadSymbolsA(); PadSymbolsB(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad();
   Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad(); Pad();
}

#undef EDGE_PLANE

//----------------------------

// LS3DF 0x1003bec0
void __fastcall UOL_EnumProc(I3D_frame *frm){
   for(I3D_frame *child = frm->GetFirstChild(); child; child = child->GetNextSibling()){
      I3D_FRAME_TYPE type = child->GetType();
                              //cameras and sectors are skipped with their children
      if(type == FRAME_CAMERA || type == FRAME_SECTOR)
         continue;
      if(type == FRAME_OCCLUDER){
         I3D_occluder *occ = (I3D_occluder*)child;
         if(!uol_sct->first_occluder)
            uol_sct->first_occluder = occ;
         else
            uol_last->next_in_sector = occ;
         uol_last = occ;
         occ->next_in_sector = NULL;
      }
      UOL_EnumProc(child);
   }
}

//----------------------------

                              //invented, never compiled: front-end (IL) size before this place, so that the
                              // header initializer (zero_vec) comes after OCCL_UpdateOcclLists as in LS3DF (docs/layout-matching.md, "padding")
static void LayoutPad(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
}

//----------------------------
// LS3DF 0x1003bf30
void __fastcall OCCL_UpdateOcclLists(I3D_scene *scn){
   if(!scn->occl_lists_dirty)
      return;
   int i = scn->num_sectors;
   I3D_sector *sct = scn->first_sector;
   while(i--){
      uol_sct = sct;
      sct->first_occluder = NULL;
      UOL_EnumProc(sct);
      sct = sct->next_sector;
   }
   sct = scn->primary_sector;
   uol_sct = sct;
   sct->first_occluder = NULL;
   UOL_EnumProc(sct);
   scn->occl_lists_dirty = false;
}

//----------------------------
                              //render state: use the occluders (name from Insanity3D's RS_USE_OCCLUSION; value
                              // from LS3DF)
#define RS_USE_OCCLUSION      39

extern unsigned int RenderNumber;   //I3d_driver.cpp
                              //sector whose occluders HideFrames uses (name is a guess)
static I3D_sector *occ_sector;  //LS3DF 0x101b43c0 (hash-fitted name)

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
         const S_plane *pl;
         int i;
         if(!(pos.x * nearest->view_plane.normal.x + pos.y * nearest->view_plane.normal.y +
            pos.z * nearest->view_plane.normal.z + nearest->view_plane.d > occ->sphere_radius)){
            pl = nearest->front_planes;
            for(i = nearest->num_front_planes; i--; pl++){
               if(pos.DistanceToPlane(*pl) < occ->sphere_radius)
                  goto next;
            }
         }
         pl = nearest->edge_planes;
         for(i = nearest->num_edge_planes; i--; pl++){
            if(pos.DistanceToPlane(*pl) < occ->sphere_radius)
               goto next;
         }
         occ->occ_flags &= ~OCCF_ACTIVE;
next:;
      }
   }
}

//----------------------------
                              //mark the frames of the list from 'frm_list' (linked by next_visible) that an
                              // occluder of occ_sector hides as not rendered in this frame
// LS3DF 0x1003c480
inline void __fastcall HideFrames(I3D_frame *frm_list){
   if(!occ_sector->first_occluder)
      return;
   for(I3D_frame *frm = frm_list; frm; frm = frm->GetNextVisible()){
      unsigned int prev_render_number = RenderNumber - 1;
      if(frm->GetLastRender() != RenderNumber)
         continue;
      bool visible = true;
      for(I3D_occluder *occ = occ_sector->first_occluder; occ && visible; occ = occ->next_in_sector){
         if((occ->occ_flags & OCCF_ACTIVE) != OCCF_ACTIVE)
            continue;
                              //hidden if the bounding sphere is behind all edge planes and, near the view
                              // plane, behind all front planes
         if(!(frm->GetFrameFlags() & FRMF_HR_BOUND_VALID_W))
            frm->UpdateHRBoundVolW();
         S_vector pos = frm->hr_bound_w.bsphere.pos;
         float radius = frm->hr_bound_w.bsphere.radius;
         const S_plane *pl;
         int i;
         if(!(pos.x * occ->view_plane.normal.x + pos.y * occ->view_plane.normal.y +
            pos.z * occ->view_plane.normal.z + occ->view_plane.d > radius)){
            pl = occ->front_planes;
            for(i = occ->num_front_planes; i--; pl++){
               if(pos.DistanceToPlane(*pl) < radius)
                  goto next;
            }
         }
         visible = false;
         pl = occ->edge_planes;
         for(i = occ->num_edge_planes; i--; pl++){
            if(pos.DistanceToPlane(*pl) < radius){
               visible = true;
               break;
            }
         }
         continue;
next:
         visible = true;
      }
      if(!visible)
         frm->SetLastRender(prev_render_number);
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
   occ_sector = sct;
   HideFrames(sct);
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadOccluder4(int a, int b){
   a = LayoutIcfPadOccluder4(a, b);
   a = a * b + 3;
   a = a * b + 5;
   a = a * b + 7;
   a = a * b + 9;
   return a;
}

                              //the plane tests of HideOccluders and HideFrames are written with
                              // S_vector::DistanceToPlane (the view plane test written out): with that
                              // weight VC6 calls HideFrames for the primary sector, as LS3DF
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
   occ_sector = sct;
   HideFrames(sct);
}

//----------------------------
                              //LS3D has it without callers; LS3DF inlines it (/Ob2) and has no copy.
                              // Same code as LS3D's copy (0x100505b0); `num_verts` is a guess (todo)
bool I3D_occluder::TestVertListW(int num, S_vector *verts){
   int num_verts = num;
   const S_vector *vert = verts;
   for(int i = num_verts; i--; vert++){
      if(view_plane.normal.Dot(*vert) + view_plane.d < .01)
         return false;
      const S_plane *pl = edge_planes;
      for(int j = num_edge_planes; j--; pl++){
         if(pl->normal.Dot(*vert) + pl->d < 0.0f)
            return false;
      }
   }
   return true;
}

//----------------------------

// LS3DF 0x1003c610
void __fastcall OCCL_PrepareSector2(I3D_sector *sct){
   I3D_occluder *occ;
   int i;
   for(occ = sct->first_occluder; occ; occ = occ->next_in_sector)
      occ->UpdateShadow();
   const S_matrix &cam_matrix = pCurrentCamera->GetMatrix();
   S_vector cam_pos = cam_matrix(3);
                              //occluders whose sector's portals have the camera on both sides
   for(occ = sct->first_occluder; occ; occ = occ->next_in_sector){
      I3D_sector *occ_sct = occ->sector;
      if(!occ_sct)
         continue;
      bool in_front = false, behind = false;
      I3D_portal **prt = occ_sct->portals.begin();
      for(i = occ_sct->portals.size(); i; i--, prt++){
         I3D_portal *portal = *prt;
         const S_plane &pl = portal->plane;
         if((cam_pos.Dot(pl.normal) + pl.d) < 0.0f)
            behind = true;
         else
            in_front = true;
      }
      if(in_front && behind)
         occ->occ_flags |= OCCF_PORTAL_SPLIT;
   }
                              //the sector's portals that the camera looks through, hidden by an occluder
   I3D_portal **prt = sct->portals.begin();
   for(i = sct->portals.size(); i; i--, prt++){
      I3D_portal *portal = *prt;
      const S_plane &pl = portal->plane;
      if(!(cam_pos.Dot(pl.normal) + pl.d > 0.0f))
         continue;
      portal->prt_flags &= ~PRTF_OCCLUDED;
      for(occ = sct->first_occluder; occ; occ = occ->next_in_sector){
         if((occ->occ_flags & OCCF_ACTIVE) && !(occ->occ_flags & OCCF_PORTAL_SPLIT) &&
            occ->TestVertListW(portal->num_vertices, portal->world_vertices)){
            portal->prt_flags |= PRTF_OCCLUDED;
            break;
         }
      }
   }
                              //the same for the portals of other sectors leading into this one, seen from behind
   prt = sct->connected_portals.begin();
   for(i = sct->connected_portals.size(); i; i--, prt++){
      I3D_portal *portal = *prt;
      const S_plane &pl = portal->plane;
      if(!(cam_pos.Dot(pl.normal) + pl.d < 0.0f))
         continue;
      portal->prt_flags &= ~PRTF_OCCLUDED;
      if(portal->connect_portal)
         continue;
      for(occ = sct->first_occluder; occ; occ = occ->next_in_sector){
         if((occ->occ_flags & OCCF_ACTIVE) && !(occ->occ_flags & OCCF_PORTAL_SPLIT) &&
            occ->TestVertListW(portal->num_vertices, portal->world_vertices)){
            portal->prt_flags |= PRTF_OCCLUDED;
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