// Collision tests (LS3DF.dll, game 1.2). The file name follows LS3D's i3d_collision.obj.
// The ray tests (TestColGeo, TestColGeo1, TestColHierarchy) keep their state in the col_... globals and walk the
// frames with TestColGeoFrame; the sphere tests (TestColSphere...) use the same globals and TestColSphereFrame.
// LS3D has the helpers as static functions (no names); the names are ours.

#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_visual.h"
#include "I3D\I3d_billboard.h"
#include "I3D\I3d_mirror.h"
#include "I3D\I3d_singlemesh.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_material.h"
#include "I3D\I3d_driver.h"
#include "IGraph\ITexture.h"

                              //ray and sphere test state (names are ours); each S_vector declaration has an empty
                              // dynamic initializer (LS3DF 0x1000de70..90 for these three; the ones of the sphere
                              // tests come after TestColHierarchy)
// LS3DF 0x1000de70 `dynamic initializer for 'col_hit_normal''
static S_vector col_hit_normal;           //LS3DF 0x100af82c, normal of the nearest hit (geometry space)
// LS3DF 0x1000de80 `dynamic initializer for 'col_from''
static S_vector col_from;                 //LS3DF 0x100af8a0, start of the ray
// LS3DF 0x1000de90 `dynamic initializer for 'col_dir''
static S_vector col_dir;                  //LS3DF 0x100af8c0, direction of the ray, normalized
static float col_radius;                  //LS3DF 0x100af8d0, sphere tests: radius of the sphere
static COLL_ENUMRET col_cb_result;        //LS3DF 0x100af824, last result of col_cb
static bool col_stop;                     //LS3DF 0x100af828, TCF_FIRST_HIT: the first hit was found
static int col_lod;                       //LS3DF 0x100af844, level of detail of the visuals
static float col_dir_len_2;               //LS3DF 0x100af848, squared length of the ray (TestCol... dir)
static I3D_frame *col_hit_frm;            //LS3DF 0x100af84c, frame of the nearest hit; NULL = none
static I3D_face_group *col_hit_fgroup;    //LS3DF 0x100af850, face group of the nearest hit
static unsigned int col_flags;            //LS3DF 0x100af854, TCF_...
static int col_hit_face[3];               //LS3DF 0x100af870, vertex indices of the face of the nearest hit
static S_vector *col_normal_out;          //LS3DF 0x100af888, not NULL: the normal of the hit is needed
static int col_lod_frame_lod;             //LS3DF 0x100af898, level of detail of col_lod_frame
static float col_hit_dist_2;              //LS3DF 0x100af89c, squared distance of the nearest hit
static I3D_scene *col_scene;              //LS3DF 0x100af8ac
static float col_dir_len;                 //LS3DF 0x100af8bc, length of the ray
static void *col_cb_user;                 //LS3DF 0x100af8cc, user data of the callbacks
static COLL_ENUMPROC *col_cb;             //LS3DF 0x100af8d4, called for each visual hit; NULL = none
static COLL_TEXELPROC *col_texel_cb;      //LS3DF 0x100af8d8, TCF_COLORKEY: called for transparent faces
static I3D_frame *col_skip_visual;        //LS3DF 0x100af8dc, its visual is not tested (its children are)
static I3D_frame *col_skip_frame;         //LS3DF 0x100af8e0, not tested with its children
static I3D_frame *col_lod_frame;          //LS3DF 0x100af8e4, TCF_LOD_FRAME: uses col_lod_frame_lod

//----------------------------
                              //TCF_FIRST_HIT: end the test at the hit of vis; true = ended
inline bool FirstHit(I3D_visual *vis){
   if(!(col_flags & TCF_FIRST_HIT))
      return false;
   col_stop = true;
   col_hit_frm = vis;
   return true;
}

                              //a solid face was hit while a texel callback is set: with TCF_IGNORE_NEARER the
                              // texel tests end and the user data (a vector) is cleared; true = the test ended
                              // (TCF_FIRST_HIT)
inline bool SolidHit(I3D_visual *vis){
   if(col_flags & TCF_IGNORE_NEARER){
      if(col_cb_user)
         *(S_vector*)col_cb_user = S_vector(0.0f, 0.0f, 0.0f);
      col_texel_cb = NULL;
   }
   return FirstHit(vis);
}

//----------------------------
                              //does the moving sphere (its line, col_radius) hit bs (as Insanity3D's FastTest_L_S;
                              // name is ours); the out-of-line copy follows TestColSphereVisual
// LS3DF 0x100152a0
inline bool TestColSphereBSphere(const I3D_bsphere &bs){
   float radius = col_radius + bs.radius;
                              //closest point of the line to the sphere's center
   float u = col_dir.Dot(bs.pos - col_from);
                              //bug: && instead of ||, never true
   if(u < -radius && u > col_dir_len + radius)
      return false;
   S_vector point_on_line = col_from + col_dir * u;
   return ((point_on_line - bs.pos).Magnitude2() < radius * radius);
}

//----------------------------
//----------------------------
                              //results of TestFaceTexel
#define FACE_RECORD           0           //keep the hit
#define FACE_SKIP             1           //transparent texel: ignore the face
#define FACE_END              2           //TCF_FIRST_HIT: the test ended

                              //texel test of a face hit at face_t (TCF_COLORKEY): asks the texel callback for faces
                              // with a transparent material; without texel callback only TCF_FIRST_HIT is checked;
                              // returns FACE_...
inline int TestFaceTexel(I3D_visual *vis, I3D_mesh_level *level, I3D_face_group *fg, const I3D_triface *face,
   const S_vector &v0, const S_vector &v1, const S_vector &v2, const S_vector &loc_from, const S_vector &loc_dir,
   float face_t){

   if(!col_texel_cb)
      return FirstHit(vis) ? FACE_END : FACE_RECORD;
   I3D_material *mat = fg->material;
   if(!mat || ((!mat->texture || !mat->texture->pixels) && IsAbsMrgZero(mat->alpha - 1.0f)) ||
      (mat->texture && mat->mat_flags <= MATF_2SIDED && IsAbsMrgZero(mat->alpha - 1.0f))){
                              //opaque material
      return SolidHit(vis) ? FACE_END : FACE_RECORD;
   }
                              //bug: passed to the texel callback, but never set
   S_vector hit_pos;
   S_col_texel texel;
   int texel_result;
   if(!mat->texture){
      texel.material = mat;
      texel_result = (*col_texel_cb)(hit_pos, face_t, vis, col_cb_user, &texel);
   }else{
                              //texture coordinates of the hit: from the line v0 - hit to the edge v1 - v2
      const I3D_vertex_mesh *mverts = (const I3D_vertex_mesh*)level->vertices.vbuf->m_Lock(
         level->vertices.base_index, 0);
      const I3D_vertex_mesh &mv0 = mverts[face->vertex[0]];
      const I3D_vertex_mesh &mv1 = mverts[face->vertex[1]];
      const I3D_vertex_mesh &mv2 = mverts[face->vertex[2]];
      S_vector edge = v2 - v1;
      S_vector to_hit = loc_dir * face_t + loc_from - v0;
      float s, r;
      LineLineIntersect(v0, to_hit, v1, edge, s, r);
      if(IsAbsMrgZero(s))
         return FACE_RECORD;
      S_vector on_edge = to_hit * s + v0;
      float edge_sum = edge.z + edge.y + edge.x;
      if(IsAbsMrgZero(edge_sum))
         return FACE_RECORD;
      r = ((on_edge.z - v1.z) + (on_edge.y - v1.y) + (on_edge.x - v1.x)) / edge_sum;
      s = 1.0f / s;
      texel.u = ((mv2.u - mv1.u) * r + mv1.u - mv0.u) * s + mv0.u;
      texel.v = ((mv2.v - mv1.v) * r + mv1.v - mv0.v) * s + mv0.v;
      texel.u = (float)fmod(texel.u, 1.0f);
      texel.v = (float)fmod(texel.v, 1.0f);
      if(texel.u < 0.0f)
         texel.u += 1.0f;
      if(texel.v < 0.0f)
         texel.v += 1.0f;
      texel.material = fg->material;
      texel_result = (*col_texel_cb)(hit_pos, face_t, vis, col_cb_user, &texel);
   }
   if(texel_result == COL_TEXEL_SOLID_END)
      return SolidHit(vis) ? FACE_END : FACE_RECORD;
   if(texel_result == COL_TEXEL_TRANSPARENT)
      return FACE_SKIP;
   return FACE_RECORD;
}

void __fastcall TestColGeoFrame(I3D_frame *frm);
void __fastcall TestColGeoVisual(I3D_visual *vis);
int I3DAPI TestColTexel(const S_vector&, float, I3D_frame*, void*, void *data);
void __fastcall TestColSphereFrame(I3D_frame *frm);
void __fastcall TestColSphereFaces(I3D_visual *vis);

//----------------------------

// LS3DF 0x1000dec0
I3D_frame *I3D_scene::TestColGeo(const S_vector &from, const S_vector &dir, unsigned int flags, float *dist,
   S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, I3D_frame *special_frm, int lod) const{

   col_stop = false;
   col_from = from;
   col_dir.SetNormalized(dir);
   col_dir_len = (float)sqrt(col_dir_len_2 = dir.Square());
   col_cb_user = user;
   col_cb = cb;
   col_cb_result = COLL_OK;
   if(flags & TCF_COLORKEY)
      col_texel_cb = texel_cb ? texel_cb : TestColTexel;
   else
      col_texel_cb = NULL;
   col_flags = flags;
   col_scene = (I3D_scene*)this;
                              //bug: with TCF_EXCLUDE_FRAME col_skip_visual keeps the value of the last test
   if(flags & TCF_EXCLUDE_FRAME){
      col_lod_frame_lod = lod;
      col_lod = lod;
      col_skip_frame = special_frm;
      col_lod_frame = NULL;
   }else{
      col_skip_frame = NULL;
      if(flags & TCF_LOD_FRAME){
         col_lod_frame_lod = lod;
         col_lod = 0;
         col_lod_frame = special_frm;
         col_skip_visual = NULL;
      }else{
         col_lod_frame_lod = lod;
         col_lod = lod;
         col_skip_visual = special_frm;
         col_lod_frame = NULL;
      }
   }
   col_normal_out = normal;
   col_hit_frm = NULL;
   col_hit_dist_2 = 1e16f;
   if(flags & TCF_EXTRA_SECTOR_3)
      TestColGeoFrame(extra_sectors[2]);
   TestColGeoFrame(primary_sector);
   if(flags & TCF_EXTRA_SECTOR_2)
      TestColGeoFrame(extra_sectors[1]);
   if(col_hit_frm){
      if(dist)
         *dist = (float)sqrt(col_hit_dist_2);
      if(normal){
         if(col_hit_frm->type != FRAME_VISUAL || !(((I3D_visual*)col_hit_frm)->vis_flags & VISF_0040))
            col_hit_normal = col_hit_normal.RotateByMatrix(col_hit_frm->GetMatrix());
         col_hit_normal.Normalize();
         *normal = col_hit_normal;
      }
   }
   return col_hit_frm;
}

//----------------------------
                              //can the ray hit box bb (name ours; inline: LS3DF calls the S_vector operators in it
                              // out of line, as an inlined body gets only the rest of the inline budget)
inline bool TestColGeoBBox(const I3D_bbox &bb){
   if(col_from.x >= bb.min.x && col_from.x <= bb.max.x &&
      col_from.y >= bb.min.y && col_from.y <= bb.max.y &&
      col_from.z >= bb.min.z && col_from.z <= bb.max.z)
      return true;
                              //the line of the ray against the box: separating axes dir x (x, y, z axis)
   S_vector center = S_vector(bb.max.x + bb.min.x, bb.max.y + bb.min.y, bb.max.z + bb.min.z) * .5f;
   S_vector to_center = center - col_from;
   float d = col_dir.x * to_center.x + col_dir.y * to_center.y + col_dir.z * to_center.z;
   S_vector diff = center - (col_from + col_dir * d);
   S_vector half_size = (bb.max - bb.min) * .5f;
   float abs_y = (float)fabs(col_dir.y);
   float abs_z = (float)fabs(col_dir.z);
   if(fabs(col_dir.z * diff.y - diff.z * col_dir.y) > abs_y * half_size.z + abs_z * half_size.y)
      return false;
   if(fabs(diff.z * col_dir.x - diff.x * col_dir.z) > fabs(col_dir.x) * half_size.z + abs_z * half_size.x)
      return false;
   if(fabs(diff.x * col_dir.y - col_dir.x * diff.y) > fabs(col_dir.x) * half_size.y + abs_y * half_size.x)
      return false;
   return true;
}

//----------------------------
                              //does the ray hit sphere bs (name ours; inline as TestColGeoBBox)
inline bool TestColGeoBSphere(const I3D_bsphere &bs){
   S_vector to_center(bs.pos.x - col_from.x, bs.pos.y - col_from.y, bs.pos.z - col_from.z);
   float d = to_center.Dot(col_dir);
   if(d < -bs.radius)
      return false;
   if(!(col_flags & TCF_RAY) && d > col_dir_len + bs.radius)
      return false;
   S_vector diff = (col_from + col_dir * d) - bs.pos;
   return (diff.Dot(diff) < bs.radius * bs.radius);
}

//----------------------------
                              //test the ray against frm's hierarchy: skip it if the ray misses its hierarchy box,
                              // test its visual if the ray hits the visual's sphere, then the children
                              //not 100%: inline budget: LS3DF calls all S_vector operators of the box and sphere
                              // tests out of line (we inline some); stack layout
// LS3DF 0x1000e370
void __fastcall TestColGeoFrame(I3D_frame *frm){
   if(frm == col_skip_frame)
      return;
   if(!(frm->frm_flags & FRMF_ON) && !(col_flags & TCF_INVISIBLE))
      return;
   const I3D_bvolume &hr_bvol = frm->GetHRBoundVolW();
   if(hr_bvol.bbox.IsValid()){
      if(!TestColGeoBBox(hr_bvol.bbox))
         return;
   }else{
                              //sectors are always entered
      if(frm->type != FRAME_SECTOR)
         return;
   }
   if(frm->GetType() == FRAME_VISUAL && frm != col_skip_visual){
      I3D_visual *vis = (I3D_visual*)frm;
      if(!(vis->vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
      if(TestColGeoBSphere(vis->unknown_184.bsphere) && (!(vis->vis_flags & VISF_1000) || !(col_flags & TCF_SKIP_VISF_1000))){
         switch(vis->GetVisualType()){
         case I3D_VISUAL_LIT_OBJECT:
         case I3D_VISUAL_BILLBOARD:
         case I3D_VISUAL_MORPH:
         case I3D_VISUAL_SINGLEMESH:
         case I3D_VISUAL_SINGLEMORPH:
         case I3D_VISUAL_MIRROR:
         case I3D_VISUAL_OBJECT:
            TestColGeoVisual(vis);
            if(col_cb_result == COLL_IGNORE_CHILDREN)
               return;
            break;
         }
      }
   }
   for(I3D_frame *child = frm->GetFirstChild(); child && !col_stop && col_cb_result != COLL_DONE;
      child = child->next_sibling)
      TestColGeoFrame(child);
}

//----------------------------
                              //test the ray against one visual: its bounding box, then (without TCF_BOX_ONLY) the
                              // faces of the mirror or of the mesh's level of detail; keeps the nearest hit in
                              // col_hit_...
                              //not 100%: inline decisions (LS3DF calls the S_vector operators of the box side
                              // tests out of line and inlines more of TestFaceTexel), registers, stack layout
// LS3DF 0x1000e780
void __fastcall TestColGeoVisual(I3D_visual *vis){
   unsigned int vis_flags = vis->vis_flags;
   S_vector loc_from, loc_dir;   //the ray in the space of the geometry
   S_matrix m;                   //world space -> geometry space
   S_matrix bb_matrix;           //world matrix of a billboard (turned to the ray)
   const I3D_bbox *bbox;
   if(vis_flags & VISF_0040){
      loc_dir = col_dir;
      loc_from = col_from;
      if(!(vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
      bbox = &vis->unknown_184.bbox;
   }else{
      if(vis->visual_type == I3D_VISUAL_BILLBOARD){
         I3D_billboard *bb = (I3D_billboard*)vis;
         switch(bb->bbrd_mode){
         case BBRD_MODE_CAMERA_LOCAL:
            {
                              //turned to the ray, the local rotation is not used
               m.Identity();
               m.SetDir3(S_vector(-col_dir.x, -col_dir.y, -col_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector up = m(1);
               (S_vector&)m.m[0] *= bb->scale.x;
               m.m[1][0] = m.m[2][0] * bb->scale.y;
               m.m[1][1] = m.m[2][1] * bb->scale.y;
               m.m[1][2] = m.m[2][2] * bb->scale.y;
               (S_vector&)m.m[2] = up * bb->scale.z;
               (S_vector&)m.m[3] = bb->GetMatrix()(3);
            }
            break;
         case BBRD_MODE_CAMERA:
            {
                              //as ProductBillMatrix, with the ray as the camera
               m.Identity();
               m.SetDir3(S_vector(-col_dir.x, -col_dir.y, -col_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector sc = bb->GetWorldScaleVector();
               S_vector up = m(1);
               m(0) *= sc.x;
               m(1) = m(2) * sc.y;
               m(2) = up * sc.z;
               m(3) = bb->GetMatrix()(3);
            }
            break;
         default:
            bb->ProductBillMatrix(col_from, &m);
         }
         bb_matrix = m;
         S_matrix m_world = m;
         m.Inverse(m_world);
      }else
         m = vis->GetInvGeoMatrix();
      loc_from = col_from * m;
      loc_dir = col_dir.RotateByMatrix(m);
      if(!(vis->vis_flags & VISF_20000))
         vis->UpdateBoundProc();
      bbox = &vis->bound_volume.bbox;
   }
                              //ray against the box: t of the entry point and the normal of its side (the
                              // sign is not set)
   float t;
   S_vector normal;
   if(!(loc_from.x >= bbox->min.x && loc_from.x <= bbox->max.x && loc_from.y >= bbox->min.y &&
      loc_from.y <= bbox->max.y && loc_from.z >= bbox->min.z && loc_from.z <= bbox->max.z)){
      t = 1e17f;
      float side_t;
      if(loc_dir.z != 0.0f && (side_t = (bbox->min.z - loc_from.z) / loc_dir.z) >= 0.0f){
         S_vector p;
         p = loc_from + loc_dir * side_t;
         if(p.x >= bbox->min.x && p.x <= bbox->max.x && p.y >= bbox->min.y && p.y <= bbox->max.y){
            t = side_t;
            normal.x = 0.0f;
            normal.y = 0.0f;
            normal.z = 1.0f;
         }
      }
      if(loc_dir.y != 0.0f && (side_t = (bbox->min.y - loc_from.y) / loc_dir.y) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.z >= bbox->min.z && p.z <= bbox->max.z && p.x >= bbox->min.x && p.x <= bbox->max.x && t > side_t){
            t = side_t;
            normal.x = 0.0f;
            normal.y = 1.0f;
            normal.z = 0.0f;
         }
      }
      if(loc_dir.x != 0.0f && (side_t = (bbox->min.x - loc_from.x) / loc_dir.x) >= 0.0f){
         S_vector p;
         p = loc_from + loc_dir * side_t;
         if(p.z >= bbox->min.z && p.z <= bbox->max.z && p.y >= bbox->min.y && p.y <= bbox->max.y && side_t < t){
            t = side_t;
            normal.x = 1.0f;
            normal.y = 0.0f;
            normal.z = 0.0f;
         }
      }
      if(loc_dir.x != 0.0f && (side_t = (bbox->max.x - loc_from.x) / loc_dir.x) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.z >= bbox->min.z && p.z <= bbox->max.z && p.y >= bbox->min.y && p.y <= bbox->max.y && t > side_t){
            t = side_t;
            normal.x = 1.0f;
            normal.y = 0.0f;
            normal.z = 0.0f;
         }
      }
      if(loc_dir.y != 0.0f && (side_t = (bbox->max.y - loc_from.y) / loc_dir.y) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.z >= bbox->min.z && p.z <= bbox->max.z && p.x >= bbox->min.x && p.x <= bbox->max.x && t > side_t){
            t = side_t;
            normal.x = 0.0f;
            normal.y = 1.0f;
            normal.z = 0.0f;
         }
      }
      if(loc_dir.z != 0.0f && (side_t = (bbox->max.z - loc_from.z) / loc_dir.z) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.x >= bbox->min.x && p.x <= bbox->max.x && p.y >= bbox->min.y && p.y <= bbox->max.y && t > side_t){
            t = side_t;
            normal.x = 0.0f;
            normal.y = 0.0f;
            normal.z = 1.0f;
         }
      }
   }else{
                              //the ray starts in the box
      t = 0.0f;
      normal = S_vector(0.0f, 0.0f, 1.0f);
   }
   float dist_2 = t * t;
   if(vis->vis_flags & VISF_0040)
      dist_2 = loc_dir.Square() * dist_2;
   if(!((col_flags & TCF_RAY) || col_dir_len_2 >= dist_2))
      return;
   if(!((col_flags & TCF_IGNORE_NEARER) || col_hit_dist_2 >= dist_2))
      return;
   if(col_flags & TCF_BOX_ONLY){
      if(col_cb && (col_cb_result = (*col_cb)(normal, (float)sqrt(dist_2), vis, col_cb_user)) > COLL_DONE)
         return;
      if(col_hit_dist_2 > dist_2){
         col_hit_dist_2 = dist_2;
         col_hit_frm = vis;
         col_hit_face[0] = col_hit_face[1] = col_hit_face[2] = 0;
         col_hit_fgroup = NULL;
                              //bug: rotated to world space here and again by TestColGeo (not by
                              // TestColHierarchy)
         col_hit_normal = !(vis->vis_flags & VISF_0040) ? normal.RotateByMatrix(vis->GetMatrix()) : normal;
      }
      return;
   }
                              //faces (Moeller-Trumbore); distances are measured in world space
   const S_matrix &geo = (vis->GetVisualType() == I3D_VISUAL_BILLBOARD) ? bb_matrix : vis->GetGeoMatrix();
   bool front = true;            //false: a nearest hit was on the back side of a 2-sided face
   float best_dist_2 = 1e16f;    //nearest face hit of the visual
   I3D_face_group *hit_fgroup = NULL;
   const I3D_triface *hit_face = NULL;
   if(vis->visual_type == I3D_VISUAL_MIRROR){
      int num_faces;
      const S_vector *verts;
      I3D_mirror *mir = (I3D_mirror*)vis;
      if(mir->num_vertices && (num_faces = mir->num_faces) != 0 && (verts = mir->vertices) != NULL){
         const I3D_triface *face = mir->faces;
         for(; num_faces > 0; num_faces--, face++){
            const S_vector &v0 = verts[face->vertex[0]];
            const S_vector &v1 = verts[face->vertex[1]];
            S_vector e1 = v1 - v0;
            S_vector e2 = verts[face->vertex[2]] - v0;
            S_vector pvec = loc_dir.Cross(e2);
            float det = e1.Dot(pvec);
            if(!(det >= 1e-6))
               continue;
            S_vector tvec = loc_from - v0;
            float u = tvec.Dot(pvec);
            if(!(u < 0.0 || u > det)){
               S_vector qvec = tvec.Cross(e1);
               float v = loc_dir.Dot(qvec);
               if(!(v >= 0.0 && u + v <= det))
                  continue;
               float face_t = e2.Dot(qvec);
               if(!(face_t < 0.0f)){
                  face_t = (1.0f / det) * face_t;
                  float face_dist_2 = (loc_from + loc_dir * face_t - loc_from).RotateByMatrix(geo).Square();
                  if(!((col_flags & TCF_RAY) || col_dir_len_2 >= face_dist_2))
                     continue;
                  if(col_texel_cb){
                     if(SolidHit(vis))
                        return;
                  }else
                  if(FirstHit(vis))
                     return;
                  if(best_dist_2 > face_dist_2){
                     best_dist_2 = face_dist_2;
                     if(col_normal_out || col_cb)
                        normal.GetNormal(v0, v1, verts[face->vertex[2]]);
                     hit_face = face;
                     if(col_flags & TCF_ANY_FACE)
                        break;
                  }
               }
            }
         }
         if(best_dist_2 < 1e16 && ((col_flags & TCF_RAY) || best_dist_2 <= col_dir_len_2)){
            if(col_cb){
               col_cb_result = (*col_cb)(normal.RotateByMatrix(geo), (float)sqrt(best_dist_2), vis, col_cb_user);
               if(col_cb_result > COLL_DONE)
                  return;
            }
            if(best_dist_2 < col_hit_dist_2){
               col_hit_normal = normal;
               col_hit_face[0] = hit_face->vertex[0];
               col_hit_dist_2 = best_dist_2;
               col_hit_fgroup = NULL;
               col_hit_frm = vis;
               col_hit_face[1] = hit_face->vertex[1];
               col_hit_face[2] = hit_face->vertex[2];
            }
         }
         return;
      }
      return;
   }
   I3D_mesh_object *mesh = ((I3D_object*)vis)->mesh;
   if(!mesh)
      return;
   I3D_mesh_level *level = mesh->lods[(vis == col_lod_frame) ? col_lod_frame_lod : col_lod];
   if(level){
      int stride;
                              //positions of the vertices
      const BYTE *verts;
      if(vis->visual_type == I3D_VISUAL_SINGLEMESH || vis->visual_type == I3D_VISUAL_SINGLEMORPH){
         verts = (const BYTE*)((I3D_singlemesh*)vis)->GetVertices(vis == col_lod_frame ? col_lod_frame_lod : col_lod);
         stride = sizeof(POS_NORM);
      }else{
         verts = (const BYTE*)level->LockVertices(MESH_LOCK_READONLY);
         stride = sizeof(I3D_vertex_mesh);
      }
      if(!verts)
         return;
      bool done = false;         //TCF_ANY_FACE: a face was hit
      for(I3D_face_group *fg = level->fgroups; fg; fg = fg->next){
         const I3D_triface *face;
         int num_faces;
         if(!(col_flags & TCF_FORCE2SIDE) && (!fg->material || !(fg->material->mat_flags & MATF_2SIDED))){
                                       //1-sided faces
            face = fg->GetFaces();
            for(num_faces = fg->num_faces; num_faces > 0; num_faces--, face++){
               const S_vector &v0 = *(const S_vector*)(verts + face->vertex[0] * stride);
               const S_vector &v1 = *(const S_vector*)(verts + face->vertex[1] * stride);
               S_vector e1 = v1 - v0;
               S_vector e2 = *(const S_vector*)(verts + face->vertex[2] * stride) - v0;
               S_vector pvec = loc_dir.Cross(e2);
               float det = e1.Dot(pvec);
               if(det < 1e-6)
                  continue;
               S_vector tvec = loc_from - v0;
               float u = tvec.Dot(pvec);
               if(!(u < 0.0 || u > det)){
                  S_vector qvec = tvec.Cross(e1);
                  float v = loc_dir.Dot(qvec);
                  if(!(v >= 0.0 && u + v <= det))
                     continue;
                  float face_t = e2.Dot(qvec);
                  if(!(face_t < 0.0f)){
                     face_t = (1.0f / det) * face_t;
                     float face_dist_2 = (loc_from + loc_dir * face_t - loc_from).RotateByMatrix(geo).Square();
                     if(!((col_flags & TCF_RAY) || col_dir_len_2 >= face_dist_2))
                        continue;
                     switch(TestFaceTexel(vis, level, fg, face, v0, v1, *(const S_vector*)(verts + face->vertex[2] * stride),
                        loc_from, loc_dir, face_t)){
                     case FACE_END:
                        return;
                     case FACE_SKIP:
                        continue;
                     }
                     if(!(best_dist_2 > face_dist_2))
                        continue;
                     best_dist_2 = face_dist_2;
                     if(col_normal_out || col_cb){
                                          //the edges are scaled for small faces
                        normal = ((*(const S_vector*)(verts + face->vertex[2] * stride) - v1) * 10000.0f).Cross(
                           (v0 - v1) * 10000.0f);
                     }
                     hit_fgroup = fg;
                     hit_face = face;
                     if(col_flags & TCF_ANY_FACE){
                        done = true;
                        break;
                     }
                  }
               }
            }
         }else{
                                       //2-sided faces
            face = fg->GetFaces();
            for(num_faces = fg->num_faces; num_faces > 0; num_faces--, face++){
               const S_vector &v0 = *(const S_vector*)(verts + face->vertex[0] * stride);
               const S_vector &v1 = *(const S_vector*)(verts + face->vertex[1] * stride);
               S_vector e1 = v1 - v0;
               S_vector e2 = *(const S_vector*)(verts + face->vertex[2] * stride) - v0;
               S_vector pvec = loc_dir.Cross(e2);
               float det = e1.Dot(pvec);
               if(!(det <= -1e-6 || det >= 1e-6))
                  continue;
               float inv_det = 1.0f / det;
               S_vector tvec = loc_from - v0;
               float u = tvec.Dot(pvec) * inv_det;
               if(!(u < 0.0 || u > 1.0)){
                  S_vector qvec = tvec.Cross(e1);
                  float v = loc_dir.Dot(qvec) * inv_det;
                  if(!(v >= 0.0 && u + v <= 1.0))
                     continue;
                  float face_t = e2.Dot(qvec) * inv_det;
                  if(face_t < 0.0f)
                     continue;
                  float face_dist_2 = ((loc_from + loc_dir * face_t) - loc_from).RotateByMatrix(geo).Square();
                  if(!((col_flags & TCF_RAY) || col_dir_len_2 >= face_dist_2))
                     continue;
                  switch(TestFaceTexel(vis, level, fg, face, v0, v1, *(const S_vector*)(verts + face->vertex[2] * stride),
                     loc_from, loc_dir, face_t)){
                  case FACE_END:
                     return;
                  case FACE_SKIP:
                     continue;
                  }
                  if(best_dist_2 > face_dist_2){
                     if(inv_det < 0.0f)
                        front = false;
                     best_dist_2 = face_dist_2;
                     if(col_normal_out || col_cb){
                        normal = ((*(const S_vector*)(verts + face->vertex[2] * stride) - v1) * 10000.0f).Cross(
                           (v0 - v1) * 10000.0f);
                                          //back side of a 2-sided material: the other normal
                        if(inv_det < 0.0f && fg->material && (fg->material->mat_flags & MATF_2SIDED)){
                           normal.x = -normal.x;
                           normal.y = -normal.y;
                           normal.z = -normal.z;
                        }
                     }
                     hit_fgroup = fg;
                     hit_face = face;
                     if(col_flags & TCF_ANY_FACE){
                        done = true;
                        break;
                     }
                  }
               }
            }
         }
         if(done)
            break;
      }
      level->UnlockVertices();
      if(best_dist_2 >= 1e16 || !((col_flags & TCF_RAY) || col_dir_len_2 >= best_dist_2))
         return;
      if(col_cb){
         col_cb_result = (*col_cb)(normal.RotateByMatrix(geo), (float)sqrt(best_dist_2), vis, col_cb_user);
         if(col_cb_result > COLL_DONE)
            return;
      }
      if(col_hit_dist_2 > best_dist_2){
                                 //a hit on a back side is a bit farther than a front hit at the same place
         col_hit_dist_2 = front ? best_dist_2 : best_dist_2 + .001f;
         col_hit_frm = vis;
         col_hit_fgroup = hit_fgroup;
         col_hit_normal = normal;
         col_hit_face[0] = hit_face->vertex[0];
         col_hit_face[1] = hit_face->vertex[1];
         col_hit_face[2] = hit_face->vertex[2];
      }
   }
}

//----------------------------
//----------------------------
                              //default texel callback (TCF_COLORKEY): solid if the texel's alpha (brightness for
                              // MATF_80000000) times the material's alpha is at least .1; without texture
                              // pixels only the material's alpha counts
                              //not 100%: LS3DF keeps u on the FPU stack and v in a stack slot (we: the other
                              // way round) and reads tex->pixels again after the size math (we keep it in ebp)
// LS3DF 0x10011300
int I3DAPI TestColTexel(const S_vector&, float, I3D_frame*, void*, void *data){
   const S_col_texel *texel = (const S_col_texel*)data;
   const I3D_material *mat = texel->material;
   const ITexture *tex = mat->texture;
   if(tex && tex->pixels){
      float u = texel->u, v = texel->v;
      unsigned int x = (int)(u * tex->size_x);
      if(x >= tex->size_x - 1u)
         x = tex->size_x - 1;
      unsigned int y = (int)(v * tex->size_y);
      if(y >= tex->size_y - 1u)
         y = tex->size_y - 1;
      float alpha;
      if(mat->mat_flags & MATF_80000000){
         const unsigned char *pixel = (const unsigned char*)&tex->pixels[tex->size_x * y + x];
         alpha = S_vector(pixel[1] * (1.0f / 255.0f), pixel[2] * (1.0f / 255.0f),
            pixel[3] * (1.0f / 255.0f)).GetBrightness();
      }else
         alpha = ((const unsigned char*)&tex->pixels[tex->size_x * y + x])[0] * (1.0f / 255.0f);
      alpha *= mat->alpha;
      if(!(alpha < .1))
         return COL_TEXEL_SOLID;
      return COL_TEXEL_TRANSPARENT;
   }
   if(mat->alpha < .1f)
      return COL_TEXEL_TRANSPARENT;
   return COL_TEXEL_SOLID;
}

//----------------------------

// LS3DF 0x10011430
I3D_frame *I3D_scene::TestColGeo1(const S_vector &from, const S_vector &dir, unsigned int flags, S_vector *hit_pos,
   S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, int lod) const{

   col_stop = false;
   col_from = from;
   col_dir.SetNormalized(dir);
   col_dir_len = (float)sqrt(col_dir_len_2 = dir.Square());
   col_cb_user = user;
   col_cb = cb;
   col_cb_result = COLL_OK;
   if(flags & TCF_COLORKEY)
      col_texel_cb = texel_cb ? texel_cb : TestColTexel;
   else
      col_texel_cb = NULL;
   col_flags = flags;
   col_scene = (I3D_scene*)this;
   col_lod_frame_lod = lod;
   col_lod = lod;
   col_lod_frame = NULL;
   col_skip_visual = NULL;
   col_skip_frame = NULL;
   col_normal_out = normal;
   col_hit_frm = NULL;
   col_hit_dist_2 = 1e16f;
   if(flags & TCF_EXTRA_SECTOR_3)
      TestColGeoFrame(extra_sectors[2]);
   TestColGeoFrame(primary_sector);
   if(flags & TCF_EXTRA_SECTOR_2)
      TestColGeoFrame(extra_sectors[1]);
   if(col_hit_frm){
      if(hit_pos)
         *hit_pos = from + col_dir * (float)sqrt(col_hit_dist_2);
      if(normal){
         if(col_hit_frm->type != FRAME_VISUAL || !(((I3D_visual*)col_hit_frm)->vis_flags & VISF_0040))
            col_hit_normal = col_hit_normal.RotateByMatrix(col_hit_frm->GetMatrix());
         col_hit_normal.Normalize();
         *normal = col_hit_normal;
      }
   }
   return col_hit_frm;
}

//----------------------------

// LS3DF 0x100118e0
I3D_frame *I3D_scene::TestColHierarchy(const S_vector &from, const S_vector &dir, I3D_frame *frm,
   I3D_COLLISION &col, unsigned int flags, I3D_frame *special_frm, int lod, COLL_ENUMPROC *cb) const{

   if(!frm)
      return NULL;
   col_stop = false;
   col_from = from;
   col_dir.SetNormalized(dir);
   col_dir_len = (float)sqrt(col_dir_len_2 = dir.Square());
   col_cb = cb;
   col_cb_user = NULL;
   col_cb_result = COLL_OK;
   col_texel_cb = (flags & TCF_COLORKEY) ? TestColTexel : NULL;
   col_flags = flags;
   col_scene = (I3D_scene*)this;
                              //bug: with TCF_EXCLUDE_FRAME col_skip_visual keeps the value of the last test
                              // (also in TestColGeo)
   if(flags & TCF_EXCLUDE_FRAME){
      col_lod_frame_lod = lod;
      col_lod = lod;
      col_skip_frame = special_frm;
      col_lod_frame = NULL;
   }else{
      col_skip_frame = NULL;
      if(flags & TCF_LOD_FRAME){
         col_lod_frame_lod = lod;
         col_lod = 0;
         col_lod_frame = special_frm;
         col_skip_visual = NULL;
      }else{
         col_lod_frame_lod = lod;
         col_lod = lod;
         col_skip_visual = special_frm;
         col_lod_frame = NULL;
      }
   }
                              //the normal is always made
   static S_vector normal_out;
   col_normal_out = &normal_out;
   col_hit_frm = NULL;
   col_hit_dist_2 = 1e16f;
   col_hit_fgroup = NULL;
   TestColGeoFrame(frm);
   if(col_hit_frm){
      col.distance = (float)sqrt(col_hit_dist_2);
      col.normal = col_hit_normal.RotateByMatrix(col_hit_frm->GetMatrix());
      col.normal.Normalize();
      col.face[0] = (unsigned short)col_hit_face[0];
      col.face[1] = (unsigned short)col_hit_face[1];
      col.face[2] = (unsigned short)col_hit_face[2];
      col.fgroup = col_hit_fgroup;
   }
   return col_hit_frm;
}

//----------------------------
                              //sphere test state (names are ours)
// LS3DF 0x10011d20 `dynamic initializer for 'col_contact''
static S_vector col_contact;              //LS3DF 0x100af87c, contact point on the faces of a visual
// LS3DF 0x10011d30 `dynamic initializer for 'col_hit_pos''
static S_vector col_hit_pos;              //LS3DF 0x100af88c, contact point of the nearest hit
// LS3DF 0x10011d40 `dynamic initializer for 'col_to''
static S_vector col_to;                   //LS3DF 0x100af8b0, end of the move (col_from + dir)
// LS3DF 0x10011d50 `dynamic initializer for 'col_bbox''
static I3D_bbox col_bbox;                 //LS3DF 0x100af858, box of the move

// LS3DF 0x10011d60
I3D_frame *I3D_scene::TestColSphere(const S_vector &from, const S_vector &dir, float radius, unsigned int flags,
   S_vector *hit_pos, I3D_frame *special_frm, COLL_ENUMPROC *cb) const{

                              //bug: the sphere tests don't reset col_stop and the level of detail globals (the
                              // values of the last ray test are used)
   col_from = from;
   col_dir.SetNormalized(dir);
   col_dir_len = (float)sqrt(col_dir_len_2 = dir.Square());
   col_to = from + dir;
   col_bbox.max = col_bbox.min = from;
   AbsorbVertex(col_bbox, col_to);
   col_bbox.min.x -= radius;
   col_bbox.min.y -= radius;
   col_bbox.min.z -= radius;
   col_bbox.max.x += radius;
   col_bbox.max.y += radius;
   col_bbox.max.z += radius;
   col_radius = radius;
   col_hit_frm = NULL;
   col_hit_dist_2 = 1e16f;
   col_flags = flags;
   col_cb = cb;
   col_cb_result = COLL_OK;
   col_cb_user = NULL;
   col_scene = (I3D_scene*)this;
                              //bug: with TCF_EXCLUDE_FRAME col_skip_visual keeps the value of the last test
   if(flags & TCF_EXCLUDE_FRAME)
      col_skip_frame = special_frm;
   else{
      col_skip_visual = special_frm;
      col_skip_frame = NULL;
   }
   TestColSphereFrame(primary_sector);
   if(flags & TCF_EXTRA_SECTOR_2)
      TestColSphereFrame(extra_sectors[1]);
   if(flags & TCF_EXTRA_SECTOR_3)
      TestColSphereFrame(extra_sectors[2]);
   if(col_hit_frm && hit_pos)
      *hit_pos = col_hit_pos;
   return col_hit_frm;
}

//----------------------------
                              //test the moving sphere against frm's hierarchy: skip it if the move misses its
                              // hierarchy sphere, test its visual if the move's box and sphere hit the visual's
                              // ones, then the children
                              //not 100%: inline budget: LS3DF calls the two S_vector constructors and
                              // Magnitude2 of the visual's sphere test out of line (we inline them; probes,
                              // asserts and an inline helper for the test don't change it); stack layout
// LS3DF 0x10012140
void __fastcall TestColSphereFrame(I3D_frame *frm){
   if(frm == col_skip_frame)
      return;
   if(!(frm->frm_flags & FRMF_ON) && !(col_flags & TCF_INVISIBLE))
      return;
   const I3D_bsphere &hr_bs = frm->GetHRBoundVolW().bsphere;
   if(hr_bs.radius > 0.0f){
      if(!TestColSphereBSphere(hr_bs))
         return;
   }else
                              //sectors are always entered
   if(frm->type != FRAME_SECTOR)
      return;
   if(frm->type == FRAME_VISUAL && frm != col_skip_visual){
      I3D_visual *vis = (I3D_visual*)frm;
      if(!(vis->GetVisFlags() & VISF_40000))
         vis->UpdateWBoundProc();
      const I3D_bvolume &bvol = vis->unknown_184;
      if(col_bbox.min.x <= bvol.bbox.max.x && bvol.bbox.min.x <= col_bbox.max.x &&
         col_bbox.min.y <= bvol.bbox.max.y && bvol.bbox.min.y <= col_bbox.max.y &&
         col_bbox.min.z <= bvol.bbox.max.z && bvol.bbox.min.z <= col_bbox.max.z){

         float radius = col_radius + bvol.bsphere.radius;
         float radius_2 = radius * radius;
         float d = ((bvol.bsphere.pos.x - col_from.x) * col_dir.x + (bvol.bsphere.pos.y - col_from.y) * col_dir.y) +
            (bvol.bsphere.pos.z - col_from.z) * col_dir.z;
                              //bug: || instead of &&, always true
         if(!(d < -radius) || d <= col_dir_len + radius){
            S_vector p(col_dir.x * d + col_from.x, col_dir.y * d + col_from.y, col_dir.z * d + col_from.z);
            S_vector diff(p.x - bvol.bsphere.pos.x, p.y - bvol.bsphere.pos.y, p.z - bvol.bsphere.pos.z);
            if(diff.Magnitude2() < radius_2 &&
               (!(vis->GetVisFlags() & VISF_1000) || !(col_flags & TCF_SKIP_VISF_1000))){
               switch(vis->GetVisualType()){
               case I3D_VISUAL_LIT_OBJECT:
               case I3D_VISUAL_BILLBOARD:
               case I3D_VISUAL_MORPH:
               case I3D_VISUAL_SINGLEMESH:
               case I3D_VISUAL_SINGLEMORPH:
               case I3D_VISUAL_MIRROR:
               case I3D_VISUAL_OBJECT:
                  col_cb_result = COLL_OK;
                  TestColSphereFaces(vis);
                  if(col_cb_result == COLL_IGNORE_CHILDREN)
                     return;
                  break;
               }
            }
         }
      }
   }
   for(I3D_frame *child = frm->first_child; child && !col_stop && col_cb_result != COLL_DONE;
      child = child->next_sibling)
      TestColSphereFrame(child);
}

//----------------------------
                              //test the moving sphere against the faces of one visual (in the space of its
                              // geometry): first the sphere at the start touching a face, then the sphere hitting
                              // a face's plane on its way; a point out of the face counts if it is near an edge;
                              // keeps the nearest hit in col_hit_...
                              //not 100%: stack layout, FPU scheduling and inline budget (LS3DF inlines more in
                              // the edge tests of the first part, less in the second); LS3DF also stores
                              // fabs((loc_to - loc_from).Square() - 1) to an unused double after computing
                              // loc_to (no source form found that keeps this dead store)
// LS3DF 0x10012520
void __fastcall TestColSphereFaces(I3D_visual *vis){
   S_vector loc_from, loc_to;    //the move in the space of the geometry
   float loc_radius;
   S_matrix m;                   //billboard: world space -> geometry space
   const S_matrix *m_inv;        //world space -> geometry space
   if(vis->vis_flags & VISF_0040){
      loc_from = col_from;
      loc_to = col_to;
      loc_radius = col_radius;
   }else{
      if(vis->visual_type == I3D_VISUAL_BILLBOARD){
         I3D_billboard *bb = (I3D_billboard*)vis;
         switch(bb->bbrd_mode){
         case BBRD_MODE_CAMERA:
            {
                              //as ProductBillMatrix, with the move as the camera
               m.Identity();
               m.SetDir3(S_vector(-col_dir.x, -col_dir.y, -col_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector sc = bb->GetWorldScaleVector();
               S_vector up = m(1);
               m(0) *= sc.x;
               m(1) = m(2) * sc.y;
               m(2) = up * sc.z;
               m(3) = bb->GetMatrix()(3);
            }
            break;
         case BBRD_MODE_CAMERA_LOCAL:
            {
                              //turned to the move, the local rotation is not used
               m.Identity();
               m.SetDir3(S_vector(-col_dir.x, -col_dir.y, -col_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector up = m(1);
               (S_vector&)m.m[0] *= bb->scale.x;
               (S_vector&)m.m[1] = m(2) * bb->scale.y;
               (S_vector&)m.m[2] = up * bb->scale.z;
               (S_vector&)m.m[3] = bb->GetMatrix()(3);
            }
            break;
         default:
            bb->ProductBillMatrix(col_from, &m);
         }
         S_matrix m_world = m;
         m.Inverse(m_world);
         m_inv = &m;
      }else
         m_inv = &vis->GetInvGeoMatrix();
      loc_from = col_from * *m_inv;
      loc_to = col_to * *m_inv;
      loc_radius = col_radius / m_inv->GetUScale();
   }
   float radius_2 = loc_radius * loc_radius;
                              //bug: also for mirrors (their scene pointer is at the place of mesh)
   I3D_mesh_object *mesh = ((I3D_object*)vis)->mesh;
   if(!mesh)
      return;
   I3D_mesh_level *level = mesh->lods[(vis == col_lod_frame) ? col_lod_frame_lod : col_lod];
   if(!level)
      return;
                              //positions of the vertices
   const BYTE *verts;
   int stride;
   if(vis->visual_type == I3D_VISUAL_SINGLEMESH || vis->visual_type == I3D_VISUAL_SINGLEMORPH){
      verts = vis == col_lod_frame ? (const BYTE*)((I3D_singlemesh*)vis)->GetVertices(col_lod_frame_lod) :
         (const BYTE*)((I3D_singlemesh*)vis)->GetVertices(col_lod);
      stride = sizeof(POS_NORM);
   }else{
      verts = (const BYTE*)level->LockVertices(MESH_LOCK_READONLY);
      stride = sizeof(I3D_vertex_mesh);
   }
   if(!verts)
      return;
   float best_t = 1e16f;         //nearest hit as a part of the move (0 = the sphere touches at the start)
   bool done = false;            //TCF_ANY_FACE: a face was hit
   for(I3D_face_group *fg = level->fgroups; fg; fg = fg->next){
      int num_faces = fg->num_faces;
      const I3D_triface *face = fg->GetFaces();
      for(; num_faces > 0; num_faces--, face++){
         const S_vector &v0 = *(const S_vector*)(verts + face->vertex[0] * stride);
         const S_vector &v1 = *(const S_vector*)(verts + face->vertex[1] * stride);
         const S_vector &v2 = *(const S_vector*)(verts + face->vertex[2] * stride);
         S_vector normal;
         normal.GetNormal(v0, v1, v2);
         normal.Normalize();
                              //distances of the move's ends from the face's plane
         float d_from = normal.Dot(loc_from - v0);
         float d_to = normal.Dot(loc_to - v0);
         if(fabs(d_from) <= loc_radius){
                              //the sphere touches the plane at the start: the nearest point of the plane
            S_vector p;
            if(d_from >= 0.0f)
               p = loc_from - normal * d_from;
            else
               p = loc_from + normal * (float)fabs(d_from);
                              //box of the face, larger by the radius
            S_vector bb_min, bb_max;
            if(v0.x < v1.x)
               bb_min.x = v0.x;
            else
               bb_min.x = v1.x;
            if(bb_min.x > v2.x)
               bb_min.x = v2.x;
            if(v0.y < v1.y)
               bb_min.y = v0.y;
            else
               bb_min.y = v1.y;
            if(bb_min.y > v2.y)
               bb_min.y = v2.y;
            if(v0.z < v1.z)
               bb_min.z = v0.z;
            else
               bb_min.z = v1.z;
            if(bb_min.z > v2.z)
               bb_min.z = v2.z;
            if(v0.x > v1.x)
               bb_max.x = v0.x;
            else
               bb_max.x = v1.x;
            if(bb_max.x < v2.x)
               bb_max.x = v2.x;
            if(v0.y > v1.y)
               bb_max.y = v0.y;
            else
               bb_max.y = v1.y;
            if(bb_max.y < v2.y)
               bb_max.y = v2.y;
            if(v0.z > v1.z)
               bb_max.z = v0.z;
            else
               bb_max.z = v1.z;
            if(bb_max.z < v2.z)
               bb_max.z = v2.z;
            bb_min.x -= loc_radius;
            bb_min.y -= loc_radius;
            bb_min.z -= loc_radius;
            bb_max.x += loc_radius;
            bb_max.y += loc_radius;
            bb_max.z += loc_radius;
            if(p.x >= bb_min.x && p.x <= bb_max.x && p.y >= bb_min.y && p.y <= bb_max.y &&
               p.z >= bb_min.z && p.z <= bb_max.z){
                              //barycentric test: p in the face
               S_vector e1 = v1 - v0;
               S_vector e2 = v2 - v0;
               float dot11 = e1.Dot(e1);
               float dot12 = e1.Dot(e2);
               float dot22 = e2.Dot(e2);
               float d1 = (p - v0).Dot(e1);
               float d2 = (p - v0).Dot(e2);
               float u = d1 * dot22 - d2 * dot12;
               float v = d2 * dot11 - d1 * dot12;
               if(u >= 0.0 && v >= 0.0 && u + v <= fabs(dot22 * dot11 - dot12 * dot12)){
                  col_contact = p;
                  best_t = 0.0f;
                  if(col_flags & TCF_ANY_FACE){
                     done = true;
                     break;
                  }
               }else{
                              //nearest points on the edges v0-v1, v2-v1, v0-v2 (bug: points before the
                              // start of an edge count too)
                  S_vector dir;
                  dir.SetNormalized(v1 - v0);
                  float t = dir.Dot(p - v0);
                  S_vector q = v0 + dir * t;
                  float dist_2 = (p - q).Magnitude2();
                  if((v1 - v0).Magnitude2() >= t * t && dist_2 <= radius_2){
                     col_contact = q;
                     best_t = 0.0f;
                     if(col_flags & TCF_ANY_FACE){
                        done = true;
                        break;
                     }
                  }else{
                     dir.SetNormalized(v1 - v2);
                     t = dir.Dot(p - v2);
                     q = v2 + dir * dir.Dot(p - v2);
                     dist_2 = (p - q).Magnitude2();
                     if((v1 - v2).Magnitude2() >= t * t && dist_2 <= radius_2){
                        col_contact = q;
                        best_t = 0.0f;
                        if(col_flags & TCF_ANY_FACE){
                           done = true;
                           break;
                        }
                     }else{
                        dir.SetNormalized(v2 - v0);
                        t = dir.Dot(p - v0);
                        q = v0 + dir * dir.Dot(p - v0);
                        dist_2 = (p - q).Magnitude2();
                        if((v0 - v2).Magnitude2() >= t * t && dist_2 <= radius_2){
                           col_contact = q;
                           best_t = 0.0f;
                           if(col_flags & TCF_ANY_FACE){
                              done = true;
                              break;
                           }
                        }
                     }
                  }
               }
            }
         }
         if(d_from > loc_radius && d_to < loc_radius){
                              //the sphere hits the plane on its way, at move_t: its point touching the plane
            float move_t = (d_from - loc_radius) / (d_from - d_to);
            S_vector p = loc_to * move_t + loc_from * (1.0f - move_t) - normal * loc_radius;
            S_vector bb_min, bb_max;
            if(v0.x < v1.x)
               bb_min.x = v0.x;
            else
               bb_min.x = v1.x;
            if(bb_min.x > v2.x)
               bb_min.x = v2.x;
            if(v0.y < v1.y)
               bb_min.y = v0.y;
            else
               bb_min.y = v1.y;
            if(bb_min.y > v2.y)
               bb_min.y = v2.y;
            if(v0.z < v1.z)
               bb_min.z = v0.z;
            else
               bb_min.z = v1.z;
            if(bb_min.z > v2.z)
               bb_min.z = v2.z;
            if(v0.x > v1.x)
               bb_max.x = v0.x;
            else
               bb_max.x = v1.x;
            if(bb_max.x < v2.x)
               bb_max.x = v2.x;
            if(v0.y > v1.y)
               bb_max.y = v0.y;
            else
               bb_max.y = v1.y;
            if(bb_max.y < v2.y)
               bb_max.y = v2.y;
            if(v0.z > v1.z)
               bb_max.z = v0.z;
            else
               bb_max.z = v1.z;
            if(bb_max.z < v2.z)
               bb_max.z = v2.z;
            bb_min.x -= loc_radius;
            bb_min.y -= loc_radius;
            bb_min.z -= loc_radius;
            bb_max.x += loc_radius;
            bb_max.y += loc_radius;
            bb_max.z += loc_radius;
            if(p.x >= bb_min.x && p.x <= bb_max.x && p.y >= bb_min.y && p.y <= bb_max.y &&
               p.z >= bb_min.z && p.z <= bb_max.z){
               S_vector e1 = v1 - v0;
               S_vector e2 = v2 - v0;
               float dot11 = e1.Dot(e1);
               float dot12 = e1.Dot(e2);
               float dot22 = e2.Dot(e2);
               float d1 = (p - v0).Dot(e1);
               float d2 = (p - v0).Dot(e2);
               float u = d1 * dot22 - d2 * dot12;
               float v = d2 * dot11 - d1 * dot12;
               if(u >= 0.0 && v >= 0.0 && u + v <= fabs(dot22 * dot11 - dot12 * dot12)){
                  if(best_t > move_t){
                     best_t = move_t;
                     col_contact = p;
                     if(col_flags & TCF_ANY_FACE){
                        done = true;
                        break;
                     }
                  }
               }else{
                              //nearest points on the edges, as above
                  S_vector dir;
                  dir.SetNormalized(v1 - v0);
                  float t = dir.Dot(p - v0);
                  S_vector q = v0 + dir * t;
                  float dist_2 = (p - q).Magnitude2();
                  if(t * t <= (v1 - v0).Magnitude2() && dist_2 <= radius_2){
                     if(best_t > move_t){
                        best_t = move_t;
                        col_contact = q;
                        if(col_flags & TCF_ANY_FACE){
                           done = true;
                           break;
                        }
                     }
                  }else{
                     dir.SetNormalized(v1 - v2);
                     t = dir.Dot(p - v2);
                     q = v2 + dir * t;
                     dist_2 = (p - q).Magnitude2();
                     if(t * t <= (v1 - v2).Magnitude2() && dist_2 <= radius_2){
                        if(best_t > move_t){
                           best_t = move_t;
                           col_contact = q;
                           if(col_flags & TCF_ANY_FACE){
                              done = true;
                              break;
                           }
                        }
                     }else{
                        dir.SetNormalized(v2 - v0);
                        t = dir.Dot(p - v0);
                        q = v0 + dir * t;
                        dist_2 = (p - q).Magnitude2();
                        if(t * t <= (v0 - v2).Magnitude2() && dist_2 <= radius_2 && best_t > move_t){
                           best_t = move_t;
                           col_contact = q;
                           if(col_flags & TCF_ANY_FACE){
                              done = true;
                              break;
                           }
                        }
                     }
                  }
               }
            }
         }
      }
      if(done)
         break;
   }
   level->UnlockVertices();
   if(best_t >= 1e16f)
      return;
                              //bug: m_inv (world -> geometry space) again instead of the geometry's matrix
   if(!(vis->vis_flags & VISF_0040))
      col_contact = col_contact * *m_inv;
   float dist_2 = (col_contact - col_from).Magnitude2();
   if(col_cb && (col_cb_result = (*col_cb)(zero_vector, (float)sqrt(dist_2), vis, col_cb_user)) >= COLL_IGNORE)
      return;
   if(col_hit_dist_2 > dist_2){
      col_hit_dist_2 = dist_2;
      col_hit_pos = col_contact;
      col_hit_frm = vis;
   }
}

//----------------------------

// LS3DF 0x10014aa0
I3D_frame *I3D_scene::TestColSphereHierarchy(const S_vector &from, const S_vector &dir, float radius, I3D_frame *frm,
   unsigned int flags, S_vector *hit_pos, I3D_frame *special_frm, COLL_ENUMPROC *cb) const{

   col_from = from;
   col_dir.SetNormalized(dir);
   col_dir_len = (float)sqrt(col_dir_len_2 = dir.Square());
   col_to = from + dir;
                              //bug: the box is not larger by the radius across the move
   col_bbox.min = from - col_dir * radius;
   col_bbox.max = col_bbox.min;
   col_bbox.Absorb(col_to + col_dir * radius);
   col_radius = radius;
   col_hit_frm = NULL;
   col_hit_dist_2 = 1e16f;
   col_flags = flags;
   col_cb = cb;
   col_cb_result = COLL_OK;
   col_cb_user = NULL;
   col_scene = (I3D_scene*)this;
   if(flags & TCF_EXCLUDE_FRAME)
      col_skip_frame = special_frm;
   else{
      col_skip_visual = special_frm;
      col_skip_frame = NULL;
   }
   TestColSphereFrame(frm);
   if(col_hit_frm && hit_pos)
      *hit_pos = col_hit_pos;
   return col_hit_frm;
}

//----------------------------

// LS3DF 0x10014dd0
void I3D_bbox::Absorb(const S_vector &v){
   if(min.x > v.x)
      min.x = v.x;
   if(max.x < v.x)
      max.x = v.x;
   if(min.y > v.y)
      min.y = v.y;
   if(max.y < v.y)
      max.y = v.y;
   if(min.z > v.z)
      min.z = v.z;
   if(max.z < v.z)
      max.z = v.z;
}

//----------------------------

                              //not 100%: inline budget: LS3DF calls both S_vector constructors in the Absorb
                              // argument out of line, we only the second one (TestColSphereHierarchy, same
                              // code, inlines them); stack layout. Two GetVisFlags()/IsOn() getters plus 22 or
                              // more ((void)0); at the start of TestColSphereBSphere give LS3DF's calls and frame
                              // (291 of 293; not used: invented weight, user); then only the x sum of
                              // col_to + col_dir * radius loads col_to first (LS3DF the product)
// LS3DF 0x10014e50
I3D_frame *I3D_scene::TestColSphereVisual(const S_vector &from, const S_vector &dir, float radius, I3D_visual *vis,
   unsigned int flags, S_vector *hit_pos) const{

   col_from = from;
   col_dir.SetNormalized(dir);
   col_dir_len = (float)sqrt(col_dir_len_2 = dir.Square());
   col_to = from + dir;
                              //bug: the box is not larger by the radius across the move
   col_bbox.min = from - col_dir * radius;
   col_bbox.max = col_bbox.min;
   col_bbox.Absorb(col_to + col_dir * radius);
   col_radius = radius;
   col_hit_frm = NULL;
   col_hit_dist_2 = 1e16f;
   col_flags = flags;
   col_cb = NULL;
   col_cb_result = COLL_OK;
   col_cb_user = NULL;
   col_scene = (I3D_scene*)this;
   if(!(vis->frm_flags & FRMF_ON) && !(flags & TCF_INVISIBLE))
      return NULL;
   if(!(vis->vis_flags & VISF_40000))
      vis->UpdateWBoundProc();
   const I3D_bbox &bbox = vis->unknown_184.bbox;
   if(col_bbox.min.x <= bbox.max.x && bbox.min.x <= col_bbox.max.x &&
      col_bbox.min.y <= bbox.max.y && bbox.min.y <= col_bbox.max.y &&
      col_bbox.min.z <= bbox.max.z && bbox.min.z <= col_bbox.max.z &&
      TestColSphereBSphere(vis->unknown_184.bsphere) &&
      (!(vis->vis_flags & VISF_1000) || !(col_flags & TCF_SKIP_VISF_1000))){

      switch(vis->GetVisualType()){
      case I3D_VISUAL_LIT_OBJECT:
      case I3D_VISUAL_BILLBOARD:
      case I3D_VISUAL_MORPH:
      case I3D_VISUAL_SINGLEMESH:
      case I3D_VISUAL_SINGLEMORPH:
      case I3D_VISUAL_MIRROR:
      case I3D_VISUAL_OBJECT:
         TestColSphereFaces(vis);
         break;
      default:
         return NULL;
      }
   }
   if(col_hit_frm && hit_pos)
      *hit_pos = col_hit_pos;
   return col_hit_frm;
}

//----------------------------

// LS3DF 0x100153b0
float I3D_scene::SphereToSphereD(float radius1, const S_vector &from1, const S_vector &to1, float radius2,
   const S_vector &from2, const S_vector &to2) const{

   S_vector dir1 = to1 - from1;
   S_vector dir2 = to2 - from2;
   S_vector rel_pos = from2 - from1;
   S_vector rel_dir = dir2 - dir1;
   float radius = radius1 + radius2;
                              //solve |rel_pos + rel_dir * t| = radius for t
   float a = rel_dir.Dot(rel_dir);
   float radius_2 = radius * radius;
   if(a <= radius_2)
      return 0.0f;
   float b = rel_dir.Dot(rel_pos) * 2.0f;
   float d = b * b - (rel_pos.Dot(rel_pos) - radius_2) * a * 4.0f;
   if(!(d < 0.0f)){
      d = (float)sqrt(d);
      float t = (d - b) * (.5f / a);
      float t2 = (-b - d) * (.5f / a);
      if(t > t2)
         t = t2;
      if(t <= 1.0f && t >= 0.0f)
         return t;
   }
   return -1.0f;
}

//----------------------------