// Collision tests (LS3DF.dll, game 1.2). The file name follows LS3D's i3d_collision.obj.
// The ray tests (TestColGeo, TestColGeo1, TestColHierarchy) keep their state in the col_... globals and walk the
// frames with TestColGeoFrame. LS3D has the helpers as static functions (no names); the names are ours.

#include "I3D\I3d_scene.h"
#include "I3D\I3d_visual.h"
#include "I3D\I3d_billboard.h"
#include "I3D\I3d_mirror.h"
#include "I3D\I3d_singlemesh.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_material.h"
#include "I3D\I3d_driver.h"
#include "IGraph\ITexture.h"

                              //texel callback results (COLL_TEXELPROC)
#define COL_TEXEL_SOLID_END   0           //solid; the texel tests may end (TCF_IGNORE_NEARER)
#define COL_TEXEL_SOLID       1
#define COL_TEXEL_TRANSPARENT 2           //ignore the face

                              //ray test state (names are ours)
static S_vector col_hit_normal;           //LS3DF 0x100af82c, normal of the nearest hit (geometry space)
static S_vector col_from;                 //LS3DF 0x100af8a0, start of the ray
static S_vector col_dir;                  //LS3DF 0x100af8c0, direction of the ray, normalized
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
      S_vector to_hit = (loc_from + loc_dir * face_t) - v0;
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

void __fastcall TestColGeoVisual(I3D_visual *vis);

//----------------------------

// LS3DF mock 0x1000dec0
I3D_frame *I3D_scene::TestColGeo(const S_vector &from, const S_vector &dir, unsigned int flags, float *dist,
   S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, I3D_frame *special_frm, int lod) const{

   OutputDebugString("I3D_frame *I3D_scene::TestColGeo(const S_vector &from, const S_vector &dir, unsigned int flags, "
      "float *dist, S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, I3D_frame *special_frm, "
      "int lod) const\n");
   return NULL;
}

//----------------------------
                              //test the ray against frm's hierarchy: skip it if the ray misses its hierarchy box,
                              // test its visual if the ray hits the visual's sphere, then the children
// LS3DF 0x1000e370
void __fastcall TestColGeoFrame(I3D_frame *frm){
   if(frm == col_skip_frame)
      return;
   if(!(frm->frm_flags & FRMF_ON) && !(col_flags & TCF_INVISIBLE))
      return;
   const I3D_bvolume &hr_bvol = frm->GetHRBoundVolW();
   if(!hr_bvol.bbox.IsValid()){
                              //sectors are always entered
      if(frm->type != FRAME_SECTOR)
         return;
   }else
   if(col_from.x < hr_bvol.bbox.min.x || !(col_from.x <= hr_bvol.bbox.max.x) || col_from.y < hr_bvol.bbox.min.y ||
      !(col_from.y <= hr_bvol.bbox.max.y) || col_from.z < hr_bvol.bbox.min.z ||
      !(col_from.z <= hr_bvol.bbox.max.z)){
                              //the line of the ray against the box: separating axes dir x (x, y, z axis)
      S_vector center = S_vector(hr_bvol.bbox.max.x + hr_bvol.bbox.min.x, hr_bvol.bbox.max.y + hr_bvol.bbox.min.y,
         hr_bvol.bbox.max.z + hr_bvol.bbox.min.z) * .5f;
      S_vector to_center = center - col_from;
      float d = col_dir.x * to_center.x + col_dir.y * to_center.y + col_dir.z * to_center.z;
      S_vector diff = center - (col_from + col_dir * d);
      S_vector half_size = (hr_bvol.bbox.max - hr_bvol.bbox.min) * .5f;
      float abs_y = (float)fabs(col_dir.y);
      float abs_z = (float)fabs(col_dir.z);
      if(abs_y * half_size.z + abs_z * half_size.y < fabs(col_dir.z * diff.y - diff.z * col_dir.y))
         return;
      if(fabs(col_dir.x) * half_size.z + abs_z * half_size.x < fabs(diff.z * col_dir.x - diff.x * col_dir.z))
         return;
      if(fabs(col_dir.x) * half_size.y + abs_y * half_size.x < fabs(diff.x * col_dir.y - col_dir.x * diff.y))
         return;
   }
   if(frm->type == FRAME_VISUAL && frm != col_skip_visual){
      I3D_visual *vis = (I3D_visual*)frm;
      if(!(vis->vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
      const I3D_bsphere &bs = vis->unknown_184.bsphere;
      S_vector to_center(bs.pos.x - col_from.x, bs.pos.y - col_from.y, bs.pos.z - col_from.z);
      float d = to_center.Dot(col_dir);
      if(d >= -bs.radius && ((col_flags & TCF_RAY) || d <= col_dir_len + bs.radius)){
         S_vector diff = (col_from + col_dir * d) - bs.pos;
         if(diff.Dot(diff) < bs.radius * bs.radius &&
            (!(vis->vis_flags & VISF_1000) || !(col_flags & TCF_SKIP_VISF_1000))){
            switch(vis->unknown_1d4){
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
   }
   for(I3D_frame *child = frm->first_child; child && !col_stop && col_cb_result != COLL_DONE;
      child = child->next_sibling)
      TestColGeoFrame(child);
}

//----------------------------
                              //test the ray against one visual: its bounding box, then (without TCF_BOX_ONLY) the
                              // faces of the mirror or of the mesh's level of detail; keeps the nearest hit in
                              // col_hit_...
// LS3DF 0x1000e780
void __fastcall TestColGeoVisual(I3D_visual *vis){
   unsigned int vis_flags = vis->vis_flags;
   S_vector loc_from, loc_dir;   //the ray in the space of the geometry
   S_matrix m;                   //world space -> geometry space
   S_matrix bb_matrix;           //world matrix of a billboard (turned to the ray)
   const I3D_bbox *bbox;
   if(!(vis_flags & VISF_0040)){
      if(vis->unknown_1d4 == I3D_VISUAL_BILLBOARD){
         I3D_billboard *bb = (I3D_billboard*)vis;
         switch(bb->bbrd_mode){
         case BBRD_MODE_CAMERA:
            {
                              //as ProductBillMatrix, with the ray as the camera
               m.Identity();
               m.SetDir3(S_vector(-col_dir.x, -col_dir.y, -col_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector sc;
               if(!bb->parent)
                  sc = bb->scale;
               else
                  sc = bb->GetMatrix().GetScale();
               S_vector up = m(1);
               (S_vector&)m.m[0] *= sc.x;
               m.m[1][0] = sc.y * m.m[2][0];
               m.m[1][1] = sc.y * m.m[2][1];
               m.m[1][2] = sc.y * m.m[2][2];
               (S_vector&)m.m[2] = up * sc.z;
               (S_vector&)m.m[3] = bb->GetMatrix()(3);
            }
            break;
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
   }else{
      loc_dir = col_dir;
      loc_from = col_from;
      if(!(vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
      bbox = &vis->unknown_184.bbox;
   }
                              //ray against the box: t of the entry point and the normal of its side (the
                              // sign is not set)
   float t;
   S_vector normal;
   if(loc_from.x < bbox->min.x || !(loc_from.x <= bbox->max.x) || loc_from.y < bbox->min.y ||
      !(loc_from.y <= bbox->max.y) || loc_from.z < bbox->min.z || !(loc_from.z <= bbox->max.z)){
      t = 1e17f;
      float side_t;
      if(loc_dir.z != 0.0f && (side_t = (bbox->min.z - loc_from.z) / loc_dir.z) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.x >= bbox->min.x && p.x <= bbox->max.x && p.y >= bbox->min.y && p.y <= bbox->max.y){
            t = side_t;
            normal = S_vector(0.0f, 0.0f, 1.0f);
         }
      }
      if(loc_dir.y != 0.0f && (side_t = (bbox->min.y - loc_from.y) / loc_dir.y) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.z >= bbox->min.z && p.z <= bbox->max.z && p.x >= bbox->min.x && p.x <= bbox->max.x && side_t < t){
            t = side_t;
            normal = S_vector(0.0f, 1.0f, 0.0f);
         }
      }
      if(loc_dir.x != 0.0f && (side_t = (bbox->min.x - loc_from.x) / loc_dir.x) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.z >= bbox->min.z && p.z <= bbox->max.z && p.y >= bbox->min.y && p.y <= bbox->max.y && side_t < t){
            t = side_t;
            normal = S_vector(1.0f, 0.0f, 0.0f);
         }
      }
      if(loc_dir.x != 0.0f && (side_t = (bbox->max.x - loc_from.x) / loc_dir.x) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.z >= bbox->min.z && p.z <= bbox->max.z && p.y >= bbox->min.y && p.y <= bbox->max.y && side_t < t){
            t = side_t;
            normal = S_vector(1.0f, 0.0f, 0.0f);
         }
      }
      if(loc_dir.y != 0.0f && (side_t = (bbox->max.y - loc_from.y) / loc_dir.y) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.z >= bbox->min.z && p.z <= bbox->max.z && p.x >= bbox->min.x && p.x <= bbox->max.x && side_t < t){
            t = side_t;
            normal = S_vector(0.0f, 1.0f, 0.0f);
         }
      }
      if(loc_dir.z != 0.0f && (side_t = (bbox->max.z - loc_from.z) / loc_dir.z) >= 0.0f){
         S_vector p = loc_from + loc_dir * side_t;
         if(p.x >= bbox->min.x && p.x <= bbox->max.x && p.y >= bbox->min.y && p.y <= bbox->max.y && side_t < t){
            t = side_t;
            normal = S_vector(0.0f, 0.0f, 1.0f);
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
   if(!((col_flags & TCF_RAY) || dist_2 <= col_dir_len_2))
      return;
   if(!((col_flags & TCF_IGNORE_NEARER) || dist_2 <= col_hit_dist_2))
      return;
   if(col_flags & TCF_BOX_ONLY){
      if(col_cb && (col_cb_result = (*col_cb)(normal, (float)sqrt(dist_2), vis, col_cb_user)) > COLL_DONE)
         return;
      if(dist_2 < col_hit_dist_2){
         col_hit_dist_2 = dist_2;
         col_hit_frm = vis;
         col_hit_face[0] = col_hit_face[1] = col_hit_face[2] = 0;
         col_hit_fgroup = NULL;
                              //bug: rotated to world space here and again by TestColGeo (not by
                              // TestColHierarchy)
         if(!(vis->vis_flags & VISF_0040))
            col_hit_normal = normal.RotateByMatrix(vis->GetMatrix());
         else
            col_hit_normal = normal;
      }
      return;
   }
                              //faces (Moeller-Trumbore); distances are measured in world space
   const S_matrix &geo = (vis->unknown_1d4 == I3D_VISUAL_BILLBOARD) ? bb_matrix : vis->GetGeoMatrix();
   float best_dist_2 = 1e16f;    //nearest face hit of the visual
   bool front = true;            //false: a nearest hit was on the back side of a 2-sided face
   const I3D_triface *hit_face = NULL;
   I3D_face_group *hit_fgroup = NULL;
   if(vis->unknown_1d4 == I3D_VISUAL_MIRROR){
      I3D_mirror *mir = (I3D_mirror*)vis;
      int num_faces;
      const S_vector *verts;
      if(!mir->num_vertices || !(num_faces = mir->num_faces) || !(verts = mir->vertices))
         return;
      const I3D_triface *face = mir->faces;
      for(; num_faces > 0; num_faces--, face++){
         const S_vector &v0 = verts[face->vertex[0]];
         const S_vector &v1 = verts[face->vertex[1]];
         const S_vector &v2 = verts[face->vertex[2]];
         S_vector e1 = v1 - v0;
         S_vector e2 = v2 - v0;
         S_vector pvec = loc_dir.Cross(e2);
         float det = e1.Dot(pvec);
         if(!(det >= 1e-6))
            continue;
         S_vector tvec = loc_from - v0;
         float u = tvec.Dot(pvec);
         if(!(u >= 0.0 && u <= det))
            continue;
         S_vector qvec = tvec.Cross(e1);
         float v = loc_dir.Dot(qvec);
         if(!(v >= 0.0 && u + v <= det))
            continue;
         float face_t = e2.Dot(qvec);
         if(!(face_t >= 0.0f))
            continue;
         face_t = (1.0f / det) * face_t;
         float face_dist_2 = ((loc_from + loc_dir * face_t) - loc_from).RotateByMatrix(geo).Square();
         if(!((col_flags & TCF_RAY) || face_dist_2 <= col_dir_len_2))
            continue;
         if(col_texel_cb){
            if(SolidHit(vis))
               return;
         }else
         if(FirstHit(vis))
            return;
         if(face_dist_2 < best_dist_2){
            best_dist_2 = face_dist_2;
            if(col_normal_out || col_cb)
               normal.GetNormal(v0, v1, v2);
            hit_face = face;
            if(col_flags & TCF_ANY_FACE)
               break;
         }
      }
      if(best_dist_2 < 1e16 && ((col_flags & TCF_RAY) || best_dist_2 <= col_dir_len_2)){
         if(col_cb){
            col_cb_result = (*col_cb)(normal.RotateByMatrix(geo), (float)sqrt(best_dist_2), vis, col_cb_user);
            if(col_cb_result > COLL_DONE)
               return;
         }
         if(best_dist_2 < col_hit_dist_2){
            col_hit_dist_2 = best_dist_2;
            col_hit_frm = vis;
            col_hit_normal = normal;
            col_hit_face[0] = hit_face->vertex[0];
            col_hit_face[1] = hit_face->vertex[1];
            col_hit_fgroup = NULL;
            col_hit_face[2] = hit_face->vertex[2];
         }
      }
      return;
   }
   I3D_mesh_object *mesh = ((I3D_object*)vis)->mesh;
   if(!mesh)
      return;
   I3D_mesh_level *level = mesh->lods[(vis == col_lod_frame) ? col_lod_frame_lod : col_lod];
   if(!level)
      return;
                              //positions of the vertices
   const BYTE *verts;
   int stride;
   if(vis->unknown_1d4 == I3D_VISUAL_SINGLEMESH || vis->unknown_1d4 == I3D_VISUAL_SINGLEMORPH){
      verts = (const BYTE*)((I3D_singlemesh*)vis)->GetVertices((vis == col_lod_frame) ? col_lod_frame_lod :
         col_lod);
      stride = sizeof(POS_NORM);
   }else{
      verts = (const BYTE*)level->LockVertices(MESH_LOCK_READONLY);
      stride = sizeof(I3D_vertex_mesh);
   }
   if(!verts)
      return;
   bool done = false;            //TCF_ANY_FACE: a face was hit
   for(I3D_face_group *fg = level->fgroups; fg; fg = fg->next){
      const I3D_triface *face;
      int num_faces;
      if(!(col_flags & TCF_FORCE2SIDE) && (!fg->material || !(fg->material->mat_flags & MATF_2SIDED))){
                              //1-sided faces
         face = fg->GetFaces();
         for(num_faces = fg->num_faces; num_faces > 0; num_faces--, face++){
            const S_vector &v0 = *(const S_vector*)(verts + face->vertex[0] * stride);
            const S_vector &v1 = *(const S_vector*)(verts + face->vertex[1] * stride);
            const S_vector &v2 = *(const S_vector*)(verts + face->vertex[2] * stride);
            S_vector e1 = v1 - v0;
            S_vector e2 = v2 - v0;
            S_vector pvec = loc_dir.Cross(e2);
            float det = e1.Dot(pvec);
            if(!(det >= 1e-6))
               continue;
            S_vector tvec = loc_from - v0;
            float u = tvec.Dot(pvec);
            if(!(u >= 0.0 && u <= det))
               continue;
            S_vector qvec = tvec.Cross(e1);
            float v = loc_dir.Dot(qvec);
            if(!(v >= 0.0 && u + v <= det))
               continue;
            float face_t = e2.Dot(qvec);
            if(!(face_t >= 0.0f))
               continue;
            face_t = (1.0f / det) * face_t;
            float face_dist_2 = ((loc_from + loc_dir * face_t) - loc_from).RotateByMatrix(geo).Square();
            if(!((col_flags & TCF_RAY) || face_dist_2 <= col_dir_len_2))
               continue;
            switch(TestFaceTexel(vis, level, fg, face, v0, v1, v2, loc_from, loc_dir, face_t)){
            case FACE_END:
               return;
            case FACE_SKIP:
               continue;
            }
            if(face_dist_2 < best_dist_2){
               best_dist_2 = face_dist_2;
               if(col_normal_out || col_cb){
                              //the edges are scaled for small faces
                  normal = ((v2 - v1) * 10000.0f).Cross((v0 - v1) * 10000.0f);
               }
               hit_fgroup = fg;
               hit_face = face;
               if(col_flags & TCF_ANY_FACE){
                  done = true;
                  break;
               }
            }
         }
      }else{
                              //2-sided faces
         face = fg->GetFaces();
         for(num_faces = fg->num_faces; num_faces > 0; num_faces--, face++){
            const S_vector &v0 = *(const S_vector*)(verts + face->vertex[0] * stride);
            const S_vector &v1 = *(const S_vector*)(verts + face->vertex[1] * stride);
            const S_vector &v2 = *(const S_vector*)(verts + face->vertex[2] * stride);
            S_vector e1 = v1 - v0;
            S_vector e2 = v2 - v0;
            S_vector pvec = loc_dir.Cross(e2);
            float det = e1.Dot(pvec);
            if(!(det <= -1e-6 || det >= 1e-6))
               continue;
            float inv_det = 1.0f / det;
            S_vector tvec = loc_from - v0;
            float u = tvec.Dot(pvec) * inv_det;
            if(!(u >= 0.0 && u <= 1.0))
               continue;
            S_vector qvec = tvec.Cross(e1);
            float v = loc_dir.Dot(qvec) * inv_det;
            if(!(v >= 0.0 && u + v <= 1.0))
               continue;
            float face_t = e2.Dot(qvec) * inv_det;
            if(!(face_t >= 0.0f))
               continue;
            float face_dist_2 = ((loc_from + loc_dir * face_t) - loc_from).RotateByMatrix(geo).Square();
            if(!((col_flags & TCF_RAY) || face_dist_2 <= col_dir_len_2))
               continue;
            switch(TestFaceTexel(vis, level, fg, face, v0, v1, v2, loc_from, loc_dir, face_t)){
            case FACE_END:
               return;
            case FACE_SKIP:
               continue;
            }
            if(face_dist_2 < best_dist_2){
               if(inv_det < 0.0f)
                  front = false;
               best_dist_2 = face_dist_2;
               if(col_normal_out || col_cb){
                  normal = ((v2 - v1) * 10000.0f).Cross((v0 - v1) * 10000.0f);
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
      if(done)
         break;
   }
   level->UnlockVertices();
   if(best_dist_2 < 1e16 && ((col_flags & TCF_RAY) || best_dist_2 <= col_dir_len_2)){
      if(col_cb){
         col_cb_result = (*col_cb)(normal.RotateByMatrix(geo), (float)sqrt(best_dist_2), vis, col_cb_user);
         if(col_cb_result > COLL_DONE)
            return;
      }
      if(best_dist_2 < col_hit_dist_2){
                              //a hit on a back side is a bit farther than a front hit at the same place
         col_hit_dist_2 = front ? best_dist_2 : best_dist_2 + .001f;
         col_hit_frm = vis;
         col_hit_normal = normal;
         col_hit_face[0] = hit_face->vertex[0];
         col_hit_face[1] = hit_face->vertex[1];
         col_hit_face[2] = hit_face->vertex[2];
         col_hit_fgroup = hit_fgroup;
      }
   }
}

//----------------------------
//----------------------------
                              //default texel callback (TCF_COLORKEY): solid if the texel's alpha (brightness for
                              // MATF_80000000) times the material's alpha is at least .1; without texture
                              // pixels only the material's alpha counts
// LS3DF 0x10011300
int I3DAPI TestColTexel(const S_vector&, float, I3D_frame*, void*, void *data){
   const S_col_texel *texel = (const S_col_texel*)data;
   const I3D_material *mat = texel->material;
   const ITexture *tex = mat->texture;
   if(!tex || !tex->pixels)
      return (mat->alpha < .1f) ? COL_TEXEL_TRANSPARENT : COL_TEXEL_SOLID;
   float u = texel->u;
   float v = texel->v;
   unsigned int x = (int)(u * tex->size_x);
   if(x >= tex->size_x - 1u)
      x = tex->size_x - 1;
   unsigned int y = (int)(v * tex->size_y);
   if(y >= tex->size_y - 1u)
      y = tex->size_y - 1;
   const unsigned char *pixel = (const unsigned char*)&tex->pixels[tex->size_x * y + x];
   float alpha;
   if(mat->mat_flags & MATF_80000000){
                              //brightness
      alpha = pixel[1] * (1.0f / 255.0f) * .3f + (pixel[2] * (1.0f / 255.0f) * .6f +
         pixel[3] * (1.0f / 255.0f) * .1f);
   }else
      alpha = pixel[0] * (1.0f / 255.0f);
   return (alpha * mat->alpha < .1) ? COL_TEXEL_TRANSPARENT : COL_TEXEL_SOLID;
}

//----------------------------

// LS3DF mock 0x10011430
I3D_frame *I3D_scene::TestColGeo1(const S_vector &from, const S_vector &dir, unsigned int flags, S_vector *hit_pos,
   S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, int lod) const{

   OutputDebugString("I3D_frame *I3D_scene::TestColGeo1(const S_vector &from, const S_vector &dir, unsigned int flags, "
      "S_vector *hit_pos, S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, int lod) const\n");
   return NULL;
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
   col_cb = cb;
   col_texel_cb = (flags & TCF_COLORKEY) ? TestColTexel : NULL;
   col_scene = (I3D_scene*)this;
   col_cb_user = NULL;
   col_flags = flags;
   col_cb_result = COLL_OK;
   col_dir_len = (float)sqrt(col_dir_len_2 = dir.Square());
                              //bug: with TCF_EXCLUDE_FRAME col_skip_visual keeps the value of the last test
                              // (also in TestColGeo)
   if(flags & TCF_EXCLUDE_FRAME){
      col_skip_frame = special_frm;
      col_lod = lod;
      col_lod_frame = NULL;
   }else{
      col_skip_frame = NULL;
      if(flags & TCF_LOD_FRAME){
         col_lod = 0;
         col_lod_frame = special_frm;
         col_skip_visual = NULL;
      }else{
         col_skip_visual = special_frm;
         col_lod = lod;
         col_lod_frame = NULL;
      }
   }
   col_lod_frame_lod = lod;
                              //the normal is always made
   static S_vector normal_out;
   col_normal_out = &normal_out;
   col_hit_frm = NULL;
   col_hit_dist_2 = 1e16f;
   col_hit_fgroup = NULL;
   TestColGeoFrame(frm);
   if(!col_hit_frm)
      return NULL;
   col.distance = (float)sqrt(col_hit_dist_2);
   col.normal = col_hit_normal.RotateByMatrix(col_hit_frm->GetMatrix());
   col.normal.Normalize();
   col.face[0] = (unsigned short)col_hit_face[0];
   col.face[1] = (unsigned short)col_hit_face[1];
   col.face[2] = (unsigned short)col_hit_face[2];
   col.fgroup = col_hit_fgroup;
   return col_hit_frm;
}

//----------------------------

// LS3DF mock 0x10011d60
I3D_frame *I3D_scene::TestColSphere(const S_vector &from, const S_vector &dir, float radius, unsigned int flags,
   S_vector*, I3D_frame *special_frm, COLL_ENUMPROC *cb) const{

   OutputDebugString("I3D_frame *I3D_scene::TestColSphere(const S_vector &from, const S_vector &dir, float radius, "
      "unsigned int flags, S_vector*, I3D_frame *special_frm, COLL_ENUMPROC *cb) const\n");
   return NULL;
}

//----------------------------

// LS3DF mock 0x10014aa0
I3D_frame *I3D_scene::TestColSphereHierarchy(const S_vector &from, const S_vector &dir, float radius, I3D_frame *frm,
   unsigned int flags, S_vector*, I3D_frame *special_frm, COLL_ENUMPROC *cb) const{

   OutputDebugString("I3D_frame *I3D_scene::TestColSphereHierarchy(const S_vector &from, const S_vector &dir, "
      "float radius, I3D_frame *frm, unsigned int flags, S_vector*, I3D_frame *special_frm, "
      "COLL_ENUMPROC *cb) const\n");
   return NULL;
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

// LS3DF mock 0x10014e50
I3D_frame *I3D_scene::TestColSphereVisual(const S_vector &from, const S_vector &dir, float radius, I3D_visual *vis,
   unsigned int flags, S_vector*) const{

   OutputDebugString("I3D_frame *I3D_scene::TestColSphereVisual(const S_vector &from, const S_vector &dir, "
      "float radius, I3D_visual *vis, unsigned int flags, S_vector*) const\n");
   return NULL;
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