// Collision tests (LS3DF.dll, game 1.2). The file name follows LS3D's i3d_collision.obj.
// The ray tests (TestColGeo, TestColGeo1, TestColHierarchy) keep their state in the col_... globals and walk the
// frames with TestColGeoFrame; the sphere tests (TestColSphere...) use the same globals and TestColSphereFrame.
// LS3D has the helpers as static functions (no names); the names are ours.

#include <assert.h>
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
// LS3DF 0x1000de70 `dynamic initializer for 'col_hit_norm''
static S_vector col_hit_norm;           //LS3DF 0x100af82c, normal of the nearest hit (geometry space) (hash-fitted name)
// LS3DF 0x1000de80 `dynamic initializer for 'tc_orig''
static S_vector tc_orig;                 //LS3DF 0x100af8a0, start of the ray (hash-fitted name)
// LS3DF 0x1000de90 `dynamic initializer for 'c_dir''
static S_vector c_dir;                  //LS3DF 0x100af8c0, direction of the ray, normalized (hash-fitted name)
static float test_rad;                  //LS3DF 0x100af8d0, sphere tests: radius of the sphere (hash-fitted name)
static COLL_ENUMRET col_cb_result;        //LS3DF 0x100af824, last result of col_callback
static bool c_stop;                     //LS3DF 0x100af828, TCF_FIRST_HIT: the first hit was found (hash-fitted name)
static int curr_ct_lod;                       //LS3DF 0x100af844, level of detail of the visuals (hash-fitted name)
static float ct_dir_len_2;               //LS3DF 0x100af848, squared length of the ray (TestCol... dir) (hash-fitted name)
static I3D_frame *col_hit_frm;            //LS3DF 0x100af84c, frame of the nearest hit; NULL = none
static I3D_face_group *col_found_face_group;    //LS3DF 0x100af850, face group of the nearest hit (hash-fitted name)
static unsigned int ray_flags;            //LS3DF 0x100af854, TCF_... (hash-fitted name)
static int colt_best_face[3];               //LS3DF 0x100af870, vertex indices of the face of the nearest hit (hash-fitted name)
static S_vector *col_normal_dest;          //LS3DF 0x100af888, not NULL: the normal of the hit is needed (hash-fitted name)
static int col_lod_frame_lod;             //LS3DF 0x100af898, level of detail of curr_col_lod_frame
static float col_best_dist_2;              //LS3DF 0x100af89c, squared distance of the nearest hit (hash-fitted name)
static I3D_scene *col_scn;              //LS3DF 0x100af8ac (hash-fitted name)
static float curr_col_dir_len;                 //LS3DF 0x100af8bc, length of the ray (hash-fitted name)
static void *cd_cb_user;                 //LS3DF 0x100af8cc, user data of the callbacks (hash-fitted name)
static COLL_ENUMPROC *col_callback;             //LS3DF 0x100af8d4, called for each visual hit; NULL = none (hash-fitted name)
static COLL_TEXELPROC *col_alpha_callback;      //LS3DF 0x100af8d8, TCF_COLORKEY: called for transparent faces (hash-fitted name)
static I3D_frame *col_skip_visual;        //LS3DF 0x100af8dc, its visual is not tested (its children are)
static I3D_frame *col_excl_frame;         //LS3DF 0x100af8e0, not tested with its children (hash-fitted name)
static I3D_frame *curr_col_lod_frame;          //LS3DF 0x100af8e4, TCF_LOD_FRAME: uses col_lod_frame_lod (hash-fitted name)

//----------------------------
                              //TCF_FIRST_HIT: end the test at the hit of vis; true = ended
inline bool FirstHit(I3D_visual *vis){
   if(!(ray_flags & TCF_FIRST_HIT))
      return false;
   col_hit_frm = vis;
   c_stop = true;
   return true;
}

                              //a solid face was hit while a texel callback is set: with TCF_IGNORE_NEARER the
                              // texel tests end and the user data (a vector) is cleared; true = the test ended
                              // (TCF_FIRST_HIT)
inline bool SolidHit(I3D_visual *vis){
   if(ray_flags & TCF_IGNORE_NEARER){
      if(cd_cb_user)
         *(S_vector*)cd_cb_user = S_vector(0.0f, 0.0f, 0.0f);
      col_alpha_callback = NULL;
   }
   return FirstHit(vis);
}

//----------------------------
                              //does the moving sphere (its line, test_rad) hit bs (as Insanity3D's FastTest_L_S;
                              // name is ours); the out-of-line copy follows TestColSphereVisual
// LS3DF 0x100152a0
inline bool TestColSphereBSphere(const I3D_bsphere &bs){
   float radius = test_rad + bs.radius;
                              //closest point of the line to the sphere's center
   float u = c_dir.Dot(bs.pos - tc_orig);
                              //bug: && instead of ||, never true
   if(u < -radius && u > curr_col_dir_len + radius)
      return false;
   S_vector point_on_line = tc_orig + c_dir * u;
   S_vector dir_to_point = point_on_line - bs.pos;
   return (dir_to_point.Magnitude2() < radius * radius);
}

//----------------------------

int I3DAPI TestColTexel(const S_vector&, float, I3D_frame*, void*, void *data);
void __fastcall TestColSphereFrame(I3D_frame *frm);
void __fastcall TestColSphereFaces(I3D_visual *vis);

//----------------------------
                              //face normal from its 3 vertices, scaled up for small faces (name is ours)
static inline void FaceNormal(S_vector &n, const S_vector &v0, const S_vector &v1, const S_vector &v2){
   S_vector a = (v2 - v1) * 10000.0f, b = (v0 - v1) * 10000.0f;
   n.x = a.y * b.z - a.z * b.y;
   n.y = a.z * b.x - a.x * b.z;
   n.z = a.x * b.y - a.y * b.x;
}

//----------------------------
                              //entry of the ray from, dir into bbox: returns its t (0: the ray starts in the box;
                              // 1e17: no side is hit) and the normal of the side (the sign is not set; name ours)
inline float TestColRayBBox(const S_vector &bbox_min, const S_vector &bbox_max, const S_vector &from, const S_vector &dir, S_vector &normal){
   if(from.x >= bbox_min.x && from.x <= bbox_max.x && from.y >= bbox_min.y &&
      from.y <= bbox_max.y && from.z >= bbox_min.z && from.z <= bbox_max.z){
      normal = S_vector(0.0f, 0.0f, 1.0f);
      return 0.0f;
   }
   float b_x, b_y, b_z;       //corner of the sides tested next (floats: LS3DF has own slots)
   b_x = bbox_min.x;
   b_y = bbox_min.y;
   b_z = bbox_min.z;
   float t = 1e17f;
                              //each side has its own t (LS3DF: initialized at the declaration, own c2 symbols)
   if(dir.z != 0.0f){
      float first_t = (bbox_min.z - from.z) / dir.z;
      if(first_t >= 0.0f){
         S_vector p = from + dir * first_t;
         if(p.x >= bbox_min.x && p.x <= bbox_max.x && p.y >= bbox_min.y && p.y <= bbox_max.y){
            t = first_t;
            normal = S_vector(0.0f, 0.0f, 1.0f);
         }
      }
   }
   if(dir.y != 0.0f){
      float side_t = (b_y - from.y) / dir.y;
      if(side_t >= 0.0f){
         S_vector p = from + dir * side_t;
         if(p.z >= bbox_min.z && p.z <= bbox_max.z && p.x >= bbox_min.x && p.x <= bbox_max.x && t > side_t){
            t = side_t;
            normal = S_vector(0.0f, 1.0f, 0.0f);
         }
      }
   }
   if(dir.x != 0.0f){
      float side_t = (b_x - from.x) / dir.x;
      if(side_t >= 0.0f){
         S_vector p = from + dir * side_t;
         if(p.z >= bbox_min.z && p.z <= bbox_max.z && p.y >= bbox_min.y && p.y <= bbox_max.y && t > side_t){
            t = side_t;
            normal = S_vector(1.0f, 0.0f, 0.0f);
         }
      }
   }
   b_x = bbox_max.x;
   b_y = bbox_max.y;
   b_z = bbox_max.z;
   if(dir.x != 0.0f){
      float side_t = (bbox_max.x - from.x) / dir.x;
      if(side_t >= 0.0f){
         S_vector p = from + dir * side_t;
         if(p.z >= bbox_min.z && p.z <= bbox_max.z && p.y >= bbox_min.y && p.y <= bbox_max.y && t > side_t){
            t = side_t;
            normal = S_vector(1.0f, 0.0f, 0.0f);
         }
      }
   }
   if(dir.y != 0.0f){
      float side_t = (b_y - from.y) / dir.y;
      if(side_t >= 0.0f){
         S_vector p = from + dir * side_t;
         if(p.z >= bbox_min.z && p.z <= bbox_max.z && p.x >= bbox_min.x && p.x <= bbox_max.x && t > side_t){
            t = side_t;
            normal = S_vector(0.0f, 1.0f, 0.0f);
         }
      }
   }
                              //a return on every path of the last side: c2 counts each and merges them into
                              // one load (LS3DF's weight of t)
   if(dir.z != 0.0f){
      float side_t = (b_z - from.z) / dir.z;
      if(side_t >= 0.0f){
         S_vector p = from + dir * side_t;
         if(p.x >= bbox_min.x && p.x <= bbox_max.x){
            if(p.y >= bbox_min.y && p.y <= bbox_max.y){
               if(t > side_t){
                  t = side_t;
                  normal = S_vector(0.0f, 0.0f, 1.0f);
                  return t;
               }
               return t;
            }
            return t;
         }
         return t;
      }
      return t;
   }
   return t;
}

//----------------------------
                              //test the ray against one visual: its bounding box, then (without TCF_BOX_ONLY) the
                              // faces of the mirror or of the mesh's level of detail; keeps the nearest hit in
                              // col_hit_...
                              //100%; keep (each changes the code):
                              // - TestColRayBBox: each side's t declared and initialized in its test's block, and
                              //   a return on every path of the last side (LS3DF's stack slots).
                              // - the mirror loop tests for the first hit with a direct return (a bool helper gives
                              //   another loop exit; docs/history.md, 2026-11-28).
                              // - box corner as 3 floats, uv0/uv1/uv2 as S_vector, one hit_pos per material block,
                              //   m declared in the else block, texel at the top of the textured block, num_faces
                              //   declared in each branch, i initialized from it, t reused as the squared distance.
                              // - SolidHit/FirstHit written out or called per site, the vectors of the mirror and the
                              //   2-sided loop declared together, operator [] of I3D_triface, u2 as a sum in the
                              //   1-sided loop, dir and dist named: c2 symbol numbers (operand orders).
                              // - face++ before every continue and at the end of the body (a guess; LS3DF steps face
                              //   at each continue site of the mesh loops).
                              // - static, defined before TestColGeoFrame and TestColGeo, and /YX in the build: VC6
                              //   emits TestColGeo, TestColGeoFrame, this function and then the out-of-line
                              //   S_vector copies (docs/codegen.md, "A precompiled header").
// LS3DF 0x1000e780
static void __fastcall TestColGeoVisual(I3D_visual *vis){
                              //stand-in: c2 symbol numbers (see above)
   S_vector loc_from, loc_dir;   //the ray in the space of the geometry
   S_matrix bb_matrix;           //world matrix of a billboard (turned to the ray)
   const I3D_bbox *bbox;
   if(vis->vis_flags & VISF_0040){
      loc_dir = c_dir;
      loc_from = tc_orig;
      if(!(vis->vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
      bbox = &vis->bound_volume_w.bbox;
   }else{
      S_matrix m;             //world space -> geometry space
      if(vis->visual_type == I3D_VISUAL_BILLBOARD){
         I3D_billboard *bb = (I3D_billboard*)vis;
         switch(bb->bbrd_mode){
         case BBRD_MODE_CAMERA:
            {
                              //as ProductBillMatrix, with the ray as the camera
               m.Identity();
               S_vector dir(-c_dir.x, -c_dir.y, -c_dir.z);
               m.SetDir3(dir, S_vector(0.0f, 1.0f, 0.0f));
               S_vector sc = bb->GetWorldScaleVector();
               S_vector up = m(1);
               m(0) *= sc.x;
               m(1) = m(2) * sc.y;
               m(2) = up * sc.z;
               m(3) = bb->GetMatrix()(3);
               bb_matrix = m;
               m.Invert();
            }
            break;
         case BBRD_MODE_CAMERA_LOCAL:
            {
                              //turned to the ray, the local rotation is not used
               m.Identity();
               m.SetDir3(S_vector(-c_dir.x, -c_dir.y, -c_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector up = m(1);
               m(0) *= bb->scale.x;
               m(1) = m(2) * bb->scale.y;
               m(2) = up * bb->scale.z;
               m(3) = bb->GetMatrix()(3);
               bb_matrix = m;
               m.Invert();
            }
            break;
         default:
            {
               bb->ProductBillMatrix(tc_orig, &m);
               bb_matrix = m;
               m.Invert();
            }
         }
      }else
         m = vis->GetInvGeoMatrix();
      loc_from = tc_orig * m;
      loc_dir = c_dir.RotateByMatrix(m);
      if(!(vis->vis_flags & VISF_20000))
         vis->UpdateBoundProc();
      bbox = &vis->bound_volume.bbox;
   }
                              //ray against the box: t of the entry point and the normal of its side (the
                              // sign is not set)
   S_vector normal;
   float t = TestColRayBBox(bbox->min, bbox->max, loc_from, loc_dir, normal);
   t *= t;                       //t is the squared distance
   if(vis->vis_flags & VISF_0040)
      t *= loc_dir.Square();
   if(!(ray_flags & TCF_RAY) && ct_dir_len_2 < t)
      return;
   if(!(ray_flags & TCF_IGNORE_NEARER) && col_best_dist_2 < t)
      return;
   if(ray_flags & TCF_BOX_ONLY){
      if(col_callback && (col_cb_result = (*col_callback)(normal, (float)sqrt(t), vis, cd_cb_user)) >= COLL_IGNORE)
         return;
      if(col_best_dist_2 > t){
         col_best_dist_2 = t;
         col_hit_frm = vis;
         colt_best_face[0] = colt_best_face[1] = colt_best_face[2] = 0;
         col_found_face_group = NULL;
                              //bug: rotated to world space here and again by TestColGeo (not by
                              // TestColHierarchy)
         if(vis->vis_flags & VISF_0040)
            col_hit_norm = normal;
         else
            col_hit_norm = normal.RotateByMatrix(vis->GetMatrix());
      }
      return;
   }
                              //faces (Moeller-Trumbore); distances are measured in world space
   const S_matrix &geo = (vis->visual_type != I3D_VISUAL_BILLBOARD) ? vis->GetGeoMatrix() : bb_matrix;
   float best_dist_2 = 1e16f;    //nearest face hit of the visual
   bool front = true;            //false: a nearest hit was on the back side of a 2-sided face
   const I3D_triface *hit_face = NULL;
   I3D_face_group *hit_fgroup = NULL;
   if(vis->visual_type == I3D_VISUAL_MIRROR){
      I3D_mirror *mir = (I3D_mirror*)vis;
      const S_vector *verts;
      if(mir->num_vertices && mir->num_faces && (verts = mir->vertices)){
                              //copies after the test: LS3DF stores num_faces only at the loop entry
         int num_faces = mir->num_faces;
         const I3D_triface *face = mir->faces;
         for(; num_faces > 0; num_faces--){
            S_vector e1, e2, pvec, tvec, qvec;
            const S_vector &v0 = verts[(*face)[0]];
            const S_vector &v1 = verts[(*face)[1]];
            const S_vector &v2 = verts[(*face)[2]];
            e1 = v1 - v0;
            e2 = v2 - v0;
            pvec = loc_dir.Cross(e2);
            float det = e1.Dot(pvec);
            if(det < 1e-6)
               { face++; continue; }
            tvec = loc_from - v0;
            float u = tvec.Dot(pvec);
            if(u < 0.0 || u > det)
               { face++; continue; }
            qvec = tvec.Cross(e1);
            float v = loc_dir.Dot(qvec);
            if(v < 0.0 || u + v > det)
               { face++; continue; }
            float face_t = e2.Dot(qvec);
            if(face_t < 0.0f)
               { face++; continue; }
            face_t = (1.0f / det) * face_t;
            S_vector dir_w = (loc_from + loc_dir * face_t - loc_from).RotateByMatrix(geo);
            float face_dist_2 = dir_w.Square();
            if(!(ray_flags & TCF_RAY) && ct_dir_len_2 < face_dist_2)
               { face++; continue; }
            if(col_alpha_callback){
                              //SolidHit and FirstHit written out: with their calls the loop exit is another
               if(ray_flags & TCF_IGNORE_NEARER){
                  if(cd_cb_user)
                     *(S_vector*)cd_cb_user = S_vector(0.0f, 0.0f, 0.0f);
                  col_alpha_callback = NULL;
               }
               if(ray_flags & TCF_FIRST_HIT){
                  col_hit_frm = vis;
                  c_stop = true;
                  return;
               }
            }else
            if(ray_flags & TCF_FIRST_HIT){
               col_hit_frm = vis;
               c_stop = true;
               return;
            }
            if(best_dist_2 > face_dist_2){
               best_dist_2 = face_dist_2;
               if(col_normal_dest || col_callback){
                  normal.GetNormal(v0, v1, v2);
               }
               hit_face = face;
               if(ray_flags & TCF_ANY_FACE)
                  break;
            }
            face++;
         }
         if(best_dist_2 >= 1e16 || (!(ray_flags & TCF_RAY) && ct_dir_len_2 < best_dist_2))
            return;
         if(col_callback){
            float dist = (float)sqrt(best_dist_2);
            col_cb_result = (*col_callback)(normal.RotateByMatrix(geo), dist, vis, cd_cb_user);
            if(col_cb_result >= COLL_IGNORE)
               return;
         }
         if(col_best_dist_2 > best_dist_2){
            col_best_dist_2 = !front ? best_dist_2 + .001f : best_dist_2;
            col_hit_frm = vis;
            col_hit_norm = normal;
            colt_best_face[0] = hit_face->vertex[0];
            colt_best_face[1] = hit_face->vertex[1];
            colt_best_face[2] = hit_face->vertex[2];
            col_found_face_group = hit_fgroup;
         }
         return;
      }
      return;
   }
   I3D_mesh_object *mesh = ((I3D_object*)vis)->mesh;
   if(!mesh)
      return;
   I3D_mesh_level *level = mesh->lods[(vis == curr_col_lod_frame) ? col_lod_frame_lod : curr_ct_lod];
   if(level){
      int stride;
                              //positions of the vertices
      const BYTE *verts;
      if(vis->visual_type == I3D_VISUAL_SINGLEMESH || vis->visual_type == I3D_VISUAL_SINGLEMORPH){
         I3D_singlemesh *smesh = (I3D_singlemesh*)vis;
         verts = (const BYTE*)smesh->GetVertices((vis == curr_col_lod_frame) ? col_lod_frame_lod : curr_ct_lod);
         stride = sizeof(POS_NORM);
      }else{
         verts = (const BYTE*)level->LockVertices(MESH_LOCK_READONLY);
         stride = sizeof(I3D_vertex_mesh);
      }
      if(!verts)
         return;
      bool done = false;         //TCF_ANY_FACE: a face was hit
      for(I3D_face_group *fg = level->fgroups; fg; fg = fg->GetNextFGroup()){
         const I3D_triface *face;
         if((ray_flags & TCF_FORCE2SIDE) || (fg->material && (fg->material->GetMatFlags() & MATF_2SIDED))){
                                       //2-sided faces
            int num_faces = fg->GetNumFaces();
            face = fg->GetFaces();
            for(int i = num_faces; i > 0; i--){
               S_vector e1, e2, pvec, tvec, qvec;
               const S_vector &v0 = *(const S_vector*)(verts + (*face)[0] * stride);
               const S_vector &v1 = *(const S_vector*)(verts + (*face)[1] * stride);
               const S_vector &v2 = *(const S_vector*)(verts + (*face)[2] * stride);
               e1 = v1 - v0;
               e2 = v2 - v0;
               pvec = loc_dir.Cross(e2);
               float det = e1.Dot(pvec);
               if(det > -1e-6 && det < 1e-6)
                  { face++; continue; }
               float inv_det = 1.0f / det;
               tvec = loc_from - v0;
               float u = tvec.Dot(pvec) * inv_det;
               if(u < 0.0 || u > 1.0)
                  { face++; continue; }
               qvec = tvec.Cross(e1);
               float v = loc_dir.Dot(qvec) * inv_det;
               if(v < 0.0 || u + v > 1.0)
                  { face++; continue; }
               float face_t = e2.Dot(qvec) * inv_det;
               if(face_t < 0.0f)
                  { face++; continue; }
               S_vector dir_w = (loc_from + loc_dir * face_t - loc_from).RotateByMatrix(geo);
               float face_dist_2 = dir_w.Square();
               if(!(ray_flags & TCF_RAY) && ct_dir_len_2 < face_dist_2)
                  { face++; continue; }
               if(col_alpha_callback){
                  if(fg->material && !((!fg->material->texture || !fg->material->texture->pixels) && IsAbsMrgZero(fg->material->GetAlpha() - 1.0f)) &&
                     !(fg->material->texture && fg->material->mat_flags <= MATF_2SIDED && IsAbsMrgZero(fg->material->GetAlpha() - 1.0f))){
                     S_vector hit_pos;       //bug: never set
                     if(fg->material->texture){
                        S_col_texel texel;
                              //texture coordinates of the hit: from the line v0 - hit to the edge v1 - v2
                        const I3D_vertex_mesh *mverts = (const I3D_vertex_mesh*)level->vertices.vbuf->m_Lock(level->vertices.base_index, 0);
                        S_vector uv0(mverts[(*face)[0]].u, mverts[(*face)[0]].v, 0.0f);
                        S_vector uv1(mverts[(*face)[1]].u, mverts[(*face)[1]].v, 0.0f);
                        S_vector uv2(mverts[(*face)[2]].u, mverts[(*face)[2]].v, 0.0f);
                        S_vector edge_dir = v2 - v1;
                        S_vector p_dir = (loc_from + loc_dir * face_t) - v0;
                        float u1, u2;
                        LineLineIntersect(v0, p_dir, v1, edge_dir, u1, u2);
                        if(!IsAbsMrgZero(u1)){
                           S_vector pp = v0 + p_dir * u1;
                           float edge_sum = edge_dir.Sum();
                           if(!IsAbsMrgZero(edge_sum)){
                              S_vector d(pp.x - v1.x, pp.y - v1.y, pp.z - v1.z);
                              u2 = d.Sum() / edge_sum;
                                                            //Insanity3D's order (ComputeUVFromPoint): uv on the edge, then from uv0
                              texel.u = (uv2.x - uv1.x) * u2 + uv1.x;
                              texel.v = (uv2.y - uv1.y) * u2 + uv1.y;
                              u1 = 1.0f / u1;
                              texel.u = (texel.u - uv0.x) * u1 + uv0.x;
                              texel.v = (texel.v - uv0.y) * u1 + uv0.y;
                              texel.u = (float)fmod(texel.u, 1.0f);
                              texel.v = (float)fmod(texel.v, 1.0f);
                              if(texel.u < 0.0f)
                                 texel.u += 1.0f;
                              if(texel.v < 0.0f)
                                 texel.v += 1.0f;
                              texel.material = fg->material;
                              int texel_result = (*col_alpha_callback)(hit_pos, face_t, vis, cd_cb_user, &texel);
                              switch(texel_result){
                              case COL_TEXEL_SOLID_END:
                                 if(ray_flags & TCF_IGNORE_NEARER){
                                    if(cd_cb_user)
                                       *(S_vector*)cd_cb_user = S_vector(0.0f, 0.0f, 0.0f);
                                    col_alpha_callback = NULL;
                                 }
                                 if(ray_flags & TCF_FIRST_HIT){
                                    col_hit_frm = vis;
                                    c_stop = true;
                                    return;
                                 }
                                 break;
                              case COL_TEXEL_TRANSPARENT:
                                 { face++; continue; }
                              }
                           }
                        }
                     }else{
                        S_col_texel texel;
                        texel.material = fg->material;
                        int texel_result = (*col_alpha_callback)(hit_pos, face_t, vis, cd_cb_user, &texel);
                        switch(texel_result){
                        case COL_TEXEL_SOLID_END:
                           if(SolidHit(vis))
                              return;
                           break;
                        case COL_TEXEL_TRANSPARENT:
                           { face++; continue; }
                        }
                     }
                  }else{
                              //opaque material
                     if(SolidHit(vis))
                        return;
                  }
               }else
               if(FirstHit(vis))
                  return;
               if(best_dist_2 > face_dist_2){
                  if(inv_det < 0.0f)
                     front = false;
                  best_dist_2 = face_dist_2;
                  if(col_normal_dest || col_callback){
                     FaceNormal(normal, v0, v1, v2);
                                       //back side of a 2-sided material: the other normal
                     if(inv_det < 0.0f && fg->material && (fg->material->mat_flags & MATF_2SIDED)){
                        normal.x = -normal.x;
                        normal.y = -normal.y;
                        normal.z = -normal.z;
                     }
                  }
                  hit_face = face;
                  hit_fgroup = fg;
                  if(ray_flags & TCF_ANY_FACE){
                     done = true;
                     break;
                  }
               }
               face++;
            }
         }else{
                                       //1-sided faces
            int num_faces = fg->GetNumFaces();
            face = fg->GetFaces();
            for(int i = num_faces; i > 0; i--){
               const S_vector &v0 = *(const S_vector*)(verts + (*face)[0] * stride);
               const S_vector &v1 = *(const S_vector*)(verts + (*face)[1] * stride);
               const S_vector &v2 = *(const S_vector*)(verts + (*face)[2] * stride);
               S_vector e1 = v1 - v0;
               S_vector e2 = v2 - v0;
               S_vector pvec = loc_dir.Cross(e2);
               float det = e1.Dot(pvec);
               if(det < 1e-6)
                  { face++; continue; }
               S_vector tvec = loc_from - v0;
               float u = tvec.Dot(pvec);
               if(u < 0.0 || u > det)
                  { face++; continue; }
               S_vector qvec = tvec.Cross(e1);
               float v = loc_dir.Dot(qvec);
                              //not a continue: face++ is at the end of the then and the else part (as LS3DF)
               if(v < 0.0 || u + v > det)
                  { face++; continue; }
               float face_t = e2.Dot(qvec);
               if(face_t < 0.0f)
                  { face++; continue; }
               face_t = (1.0f / det) * face_t;
               S_vector dir_w = (loc_from + loc_dir * face_t - loc_from).RotateByMatrix(geo);
               float face_dist_2 = dir_w.Square();
               if(!(ray_flags & TCF_RAY) && ct_dir_len_2 < face_dist_2)
                  { face++; continue; }
               if(col_alpha_callback){
                  if(fg->material && !((!fg->material->texture || !fg->material->texture->pixels) && IsAbsMrgZero(fg->material->GetAlpha() - 1.0f)) &&
                     !(fg->material->texture && fg->material->mat_flags <= MATF_2SIDED && IsAbsMrgZero(fg->material->GetAlpha() - 1.0f))){
                     S_vector hit_pos;       //bug: never set
                     if(fg->material->texture){
                        S_col_texel texel;
                              //texture coordinates of the hit: from the line v0 - hit to the edge v1 - v2
                        const I3D_vertex_mesh *mverts = (const I3D_vertex_mesh*)level->vertices.vbuf->m_Lock(level->vertices.base_index, 0);
                        S_vector uv0(mverts[(*face)[0]].u, mverts[(*face)[0]].v, 0.0f);
                        S_vector uv1(mverts[(*face)[1]].u, mverts[(*face)[1]].v, 0.0f);
                        S_vector uv2(mverts[(*face)[2]].u, mverts[(*face)[2]].v, 0.0f);
                        S_vector edge_dir = v2 - v1;
                        S_vector p_dir = (loc_from + loc_dir * face_t) - v0;
                        float u1, u2;
                        LineLineIntersect(v0, p_dir, v1, edge_dir, u1, u2);
                        if(!IsAbsMrgZero(u1)){
                           S_vector pp = v0 + p_dir * u1;
                           float edge_sum = edge_dir.Sum();
                           if(!IsAbsMrgZero(edge_sum)){
                              S_vector d(pp.x - v1.x, pp.y - v1.y, pp.z - v1.z);
                              u2 = (d.x + d.y + d.z) / edge_sum;
                                                            //Insanity3D's order (ComputeUVFromPoint): uv on the edge, then from uv0
                              texel.u = (uv2.x - uv1.x) * u2 + uv1.x;
                              texel.v = (uv2.y - uv1.y) * u2 + uv1.y;
                              u1 = 1.0f / u1;
                              texel.u = (texel.u - uv0.x) * u1 + uv0.x;
                              texel.v = (texel.v - uv0.y) * u1 + uv0.y;
                              texel.u = (float)fmod(texel.u, 1.0f);
                              texel.v = (float)fmod(texel.v, 1.0f);
                              if(texel.u < 0.0f)
                                 texel.u += 1.0f;
                              if(texel.v < 0.0f)
                                 texel.v += 1.0f;
                              texel.material = fg->material;
                              int texel_result = (*col_alpha_callback)(hit_pos, face_t, vis, cd_cb_user, &texel);
                              switch(texel_result){
                              case COL_TEXEL_SOLID_END:
                                 if(SolidHit(vis))
                                    return;
                                 break;
                              case COL_TEXEL_TRANSPARENT:
                                 { face++; continue; }
                              }
                           }
                        }
                     }else{
                        S_col_texel texel;
                        texel.material = fg->material;
                        int texel_result = (*col_alpha_callback)(hit_pos, face_t, vis, cd_cb_user, &texel);
                        switch(texel_result){
                        case COL_TEXEL_SOLID_END:
                           if(SolidHit(vis))
                              return;
                           break;
                        case COL_TEXEL_TRANSPARENT:
                           { face++; continue; }
                        }
                     }
                  }else{
                              //opaque material
                     if(ray_flags & TCF_IGNORE_NEARER){
                        if(cd_cb_user)
                           *(S_vector*)cd_cb_user = S_vector(0.0f, 0.0f, 0.0f);
                        col_alpha_callback = NULL;
                     }
                     if(ray_flags & TCF_FIRST_HIT){
                        col_hit_frm = vis;
                        c_stop = true;
                        return;
                     }
                  }
               }else
               if(ray_flags & TCF_FIRST_HIT){
                  col_hit_frm = vis;
                  c_stop = true;
                  return;
               }
               if(best_dist_2 > face_dist_2){
                  best_dist_2 = face_dist_2;
                  if(col_normal_dest || col_callback){
                     FaceNormal(normal, v0, v1, v2);
                  }
                  hit_face = face;
                  hit_fgroup = fg;
                  if(ray_flags & TCF_ANY_FACE){
                     done = true;
                     break;
                  }
               }
               face++;
            }
         }
         if(done)
            break;
      }
      level->UnlockVertices();
      if(best_dist_2 >= 1e16 || (!(ray_flags & TCF_RAY) && ct_dir_len_2 < best_dist_2))
         return;
      if(col_callback){
         float dist = (float)sqrt(best_dist_2);
         col_cb_result = (*col_callback)(normal.RotateByMatrix(geo), dist, vis, cd_cb_user);
         if(col_cb_result >= COLL_IGNORE)
            return;
      }
      if(col_best_dist_2 > best_dist_2){
                                 //a hit on a back side is a bit farther than a front hit at the same place
         col_best_dist_2 = !front ? best_dist_2 + .001f : best_dist_2;
         col_hit_frm = vis;
         col_hit_norm = normal;
         colt_best_face[0] = hit_face->vertex[0];
         colt_best_face[1] = hit_face->vertex[1];
         colt_best_face[2] = hit_face->vertex[2];
         col_found_face_group = hit_fgroup;
      }
   }
}

//----------------------------
                              //can the ray hit the box bb_min - bb_max (name ours; inline: LS3DF calls the S_vector
                              // operators in it out of line, as an inlined body gets only the rest of the inline
                              // budget)
inline bool TestColGeoBBox(const S_vector &bb_min, const S_vector &bb_max){
   if(tc_orig.x >= bb_min.x && tc_orig.x <= bb_max.x &&
      tc_orig.y >= bb_min.y && tc_orig.y <= bb_max.y &&
      tc_orig.z >= bb_min.z && tc_orig.z <= bb_max.z)
      return true;
                              //the line of the ray against the box: separating axes dir x (x, y, z axis)
   S_vector center = (bb_max + bb_min) * .5f;
   S_vector to_center = center - tc_orig;
   float d = c_dir.x * to_center.x + c_dir.y * to_center.y + c_dir.z * to_center.z;
   S_vector point_on_line = tc_orig + c_dir * d;
   S_vector diff = center - point_on_line;
   S_vector half_size = (bb_max - bb_min) * .5f;
   float rhs = half_size.y * (float)fabs(c_dir.z) + half_size.z * (float)fabs(c_dir.y);
   if(fabs(c_dir.z * diff.y - diff.z * c_dir.y) > rhs)
      return false;
   rhs = half_size.x * (float)fabs(c_dir.z) + half_size.z * (float)fabs(c_dir.x);
   if(fabs(diff.z * c_dir.x - diff.x * c_dir.z) > rhs)
      return false;
   rhs = half_size.x * (float)fabs(c_dir.y) + half_size.y * (float)fabs(c_dir.x);
   if(fabs(diff.x * c_dir.y - c_dir.x * diff.y) > rhs)
      return false;
   return true;
}

//----------------------------
                              //does the ray hit sphere bs (name ours; inline as TestColGeoBBox; Insanity3D's
                              // pickBSphereTest)
inline bool TestColGeoBSphere(const I3D_bsphere &bs){
   float u = (bs.pos - tc_orig).Dot(c_dir);
   if(u < -bs.radius)
      return false;
   if(!(ray_flags & TCF_RAY) && u > curr_col_dir_len + bs.radius)
      return false;
   S_vector point_on_line = tc_orig + c_dir * u;
   S_vector dir = point_on_line - bs.pos;
   float dist_2 = dir.Dot(dir);
   if(dist_2 >= (bs.radius * bs.radius))
      return false;
   return true;
}

//----------------------------
                              //test the ray against frm's hierarchy: skip it if the ray misses its hierarchy box,
                              // test its visual if the ray hits the visual's sphere, then the children
// LS3DF 0x1000e370
static void __fastcall TestColGeoFrame(I3D_frame *frm){
   if(frm == col_excl_frame)
      return;
   if(!(frm->frm_flags & FRMF_ON) && !(ray_flags & TCF_INVISIBLE))
      return;
   const I3D_bvolume &hr_bvol = frm->GetHRBoundVolW();
   if(hr_bvol.bbox.IsValid()){
      if(!TestColGeoBBox(hr_bvol.bbox.min, hr_bvol.bbox.max))
         return;
   }else{
                              //sectors are always entered
      if(frm->GetType() != FRAME_SECTOR)
         return;
   }
   if(frm->GetType() == FRAME_VISUAL && frm != col_skip_visual){
      I3D_visual *vis = (I3D_visual*)frm;
      if(TestColGeoBSphere(vis->GetBoundVolW().bsphere) && (!(vis->vis_flags & VISF_1000) || !(ray_flags & TCF_SKIP_VISF_1000))){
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
   for(I3D_frame *child = frm->first_child; child && !c_stop && col_cb_result != COLL_DONE;
      child = child->next_sibling)
      TestColGeoFrame(child);
}

//----------------------------

// LS3DF 0x1000dec0
I3D_frame *I3D_scene::TestColGeo(const S_vector &from, const S_vector &dir, unsigned int flags, float *dist,
   S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, I3D_frame *special_frm, int lod) const{

   c_stop = false;
   tc_orig = from;
   c_dir.SetNormalized(dir);
   curr_col_dir_len = (float)sqrt(ct_dir_len_2 = dir.Square());
   cd_cb_user = user;
   col_callback = cb;
   col_cb_result = COLL_OK;
   if(flags & TCF_COLORKEY)
      col_alpha_callback = texel_cb ? texel_cb : TestColTexel;
   else
      col_alpha_callback = NULL;
   ray_flags = flags;
   col_scn = (I3D_scene*)this;
                              //bug: with TCF_EXCLUDE_FRAME col_skip_visual keeps the value of the last test
   if(flags & TCF_EXCLUDE_FRAME){
      col_lod_frame_lod = lod;
      curr_ct_lod = lod;
      col_excl_frame = special_frm;
      curr_col_lod_frame = NULL;
   }else{
      col_excl_frame = NULL;
      if(flags & TCF_LOD_FRAME){
         col_lod_frame_lod = lod;
         curr_ct_lod = 0;
         curr_col_lod_frame = special_frm;
         col_skip_visual = NULL;
      }else{
         col_lod_frame_lod = lod;
         curr_ct_lod = lod;
         col_skip_visual = special_frm;
         curr_col_lod_frame = NULL;
      }
   }
   col_normal_dest = normal;
   col_hit_frm = NULL;
   col_best_dist_2 = 1e16f;
   if(flags & TCF_EXTRA_SECTOR_3)
      TestColGeoFrame(extra_sectors[2]);
   TestColGeoFrame(primary_sector);
   if(flags & TCF_EXTRA_SECTOR_2)
      TestColGeoFrame(extra_sectors[1]);
   if(col_hit_frm){
      if(dist)
         *dist = (float)sqrt(col_best_dist_2);
      if(normal){
         if(col_hit_frm->type != FRAME_VISUAL || !(((I3D_visual*)col_hit_frm)->vis_flags & VISF_0040))
            col_hit_norm = col_hit_norm.RotateByMatrix(col_hit_frm->GetMatrix());
         col_hit_norm.Normalize();
         *normal = col_hit_norm;
      }
   }
   return col_hit_frm;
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
   if(tex && tex->pixels){
      float u = texel->u, v = texel->v;
      unsigned int x = min((unsigned int)(int)(u * tex->size_x), tex->size_x - 1u);
      unsigned int y = min((unsigned int)(int)(v * tex->size_y), tex->size_y - 1u);
      float alpha;
                              //pixels read through mat->texture (a guess: LS3DF reads them again)
      if(mat->mat_flags & MATF_80000000){
         const unsigned char *pixel = (const unsigned char*)&mat->texture->pixels[tex->size_x * y + x];
         alpha = S_vector(pixel[1] * (1.0f / 255.0f), pixel[2] * (1.0f / 255.0f),
            pixel[3] * (1.0f / 255.0f)).GetBrightness();
      }else
         alpha = ((const unsigned char*)&mat->texture->pixels[tex->size_x * y + x])[0] * (1.0f / 255.0f);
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

   c_stop = false;
   tc_orig = from;
   c_dir.SetNormalized(dir);
   curr_col_dir_len = (float)sqrt(ct_dir_len_2 = dir.Square());
   cd_cb_user = user;
   col_callback = cb;
   col_cb_result = COLL_OK;
   if(flags & TCF_COLORKEY)
      col_alpha_callback = texel_cb ? texel_cb : TestColTexel;
   else
      col_alpha_callback = NULL;
   ray_flags = flags;
   col_scn = (I3D_scene*)this;
   col_lod_frame_lod = lod;
   curr_ct_lod = lod;
   curr_col_lod_frame = NULL;
   col_skip_visual = NULL;
   col_excl_frame = NULL;
   col_normal_dest = normal;
   col_hit_frm = NULL;
   col_best_dist_2 = 1e16f;
   if(flags & TCF_EXTRA_SECTOR_3)
      TestColGeoFrame(extra_sectors[2]);
   TestColGeoFrame(primary_sector);
   if(flags & TCF_EXTRA_SECTOR_2)
      TestColGeoFrame(extra_sectors[1]);
   if(col_hit_frm){
      if(hit_pos)
         *hit_pos = from + c_dir * (float)sqrt(col_best_dist_2);
      if(normal){
         if(col_hit_frm->type != FRAME_VISUAL || !(((I3D_visual*)col_hit_frm)->vis_flags & VISF_0040))
            col_hit_norm = col_hit_norm.RotateByMatrix(col_hit_frm->GetMatrix());
         col_hit_norm.Normalize();
         *normal = col_hit_norm;
      }
   }
   return col_hit_frm;
}

//----------------------------

                              //invented, adds no code or data: each instance of a template class with a static
                              // member counts in the numbers of the static guards ($S22 -> $S58), which give them
                              // LS3DF's place in .bss (docs/layout-matching.md)
template<int n> struct S_layout_pad{
   static int count;
   enum{ N = S_layout_pad<n - 1>::N };
};
template<int n> int S_layout_pad<n>::count = 0;
template<> struct S_layout_pad<0>{ enum{ N = 0 }; };
enum{ LAYOUT_PAD = S_layout_pad<36>::N };

//----------------------------

// LS3DF 0x100118e0
I3D_frame *I3D_scene::TestColHierarchy(const S_vector &from, const S_vector &dir, I3D_frame *frm,
   I3D_COLLISION &col, unsigned int flags, I3D_frame *special_frm, int lod, COLL_ENUMPROC *cb) const{

   if(!frm)
      return NULL;
   c_stop = false;
   tc_orig = from;
   c_dir.SetNormalized(dir);
   curr_col_dir_len = (float)sqrt(ct_dir_len_2 = dir.Square());
   col_callback = cb;
   cd_cb_user = NULL;
   col_cb_result = COLL_OK;
   col_alpha_callback = (flags & TCF_COLORKEY) ? TestColTexel : NULL;
   ray_flags = flags;
   col_scn = (I3D_scene*)this;
                              //bug: with TCF_EXCLUDE_FRAME col_skip_visual keeps the value of the last test
                              // (also in TestColGeo)
   if(flags & TCF_EXCLUDE_FRAME){
      col_lod_frame_lod = lod;
      curr_ct_lod = lod;
      col_excl_frame = special_frm;
      curr_col_lod_frame = NULL;
   }else{
      col_excl_frame = NULL;
      if(flags & TCF_LOD_FRAME){
         col_lod_frame_lod = lod;
         curr_ct_lod = 0;
         curr_col_lod_frame = special_frm;
         col_skip_visual = NULL;
      }else{
         col_lod_frame_lod = lod;
         curr_ct_lod = lod;
         col_skip_visual = special_frm;
         curr_col_lod_frame = NULL;
      }
   }
                              //the normal is always made
   static S_vector normal_dest;   //hash-fitted name
   col_normal_dest = &normal_dest;
   col_hit_frm = NULL;
   col_best_dist_2 = 1e16f;
   col_found_face_group = NULL;
   TestColGeoFrame(frm);
   if(col_hit_frm){
      col.distance = (float)sqrt(col_best_dist_2);
      col.normal = col_hit_norm.RotateByMatrix(col_hit_frm->GetMatrix());
      col.normal.Normalize();
      col.face[0] = (unsigned short)colt_best_face[0];
      col.face[1] = (unsigned short)colt_best_face[1];
      col.face[2] = (unsigned short)colt_best_face[2];
      col.fgroup = col_found_face_group;
   }
   return col_hit_frm;
}

//----------------------------
                              //sphere test state (names are ours)
// LS3DF 0x10011d20 `dynamic initializer for 'col_touch_pos''
static S_vector col_touch_pos;              //LS3DF 0x100af87c, contact point on the faces of a visual (hash-fitted name)
// LS3DF 0x10011d30 `dynamic initializer for 'col_found_point''
static S_vector col_found_point;              //LS3DF 0x100af88c, contact point of the nearest hit (hash-fitted name)
// LS3DF 0x10011d40 `dynamic initializer for 'ct_dest''
static S_vector ct_dest;                   //LS3DF 0x100af8b0, end of the move (tc_orig + dir) (hash-fitted name)
// LS3DF 0x10011d50 `dynamic initializer for 'col_bbox''
static I3D_bbox col_bbox;                 //LS3DF 0x100af858, box of the move

                              //does the box of the move overlap bbox (name ours)
inline bool TestColSphereBBox(const I3D_bbox &bbox){
   return (col_bbox.min.x <= bbox.max.x && bbox.min.x <= col_bbox.max.x &&
      col_bbox.min.y <= bbox.max.y && bbox.min.y <= col_bbox.max.y &&
      col_bbox.min.z <= bbox.max.z && bbox.min.z <= col_bbox.max.z);
}

//----------------------------

// LS3DF 0x10011d60
I3D_frame *I3D_scene::TestColSphere(const S_vector &from, const S_vector &dir, float radius, unsigned int flags,
   S_vector *hit_pos, I3D_frame *special_frm, COLL_ENUMPROC *cb) const{

                              //bug: the sphere tests don't reset c_stop and the level of detail globals (the
                              // values of the last ray test are used)
   tc_orig = from;
   c_dir.SetNormalized(dir);
   curr_col_dir_len = (float)sqrt(ct_dir_len_2 = dir.Square());
   ct_dest = from + dir;
   col_bbox.max = col_bbox.min = from;
   AbsorbVertex(col_bbox, ct_dest);
   col_bbox.min.x -= radius;
   col_bbox.min.y -= radius;
   col_bbox.min.z -= radius;
   col_bbox.max.x += radius;
   col_bbox.max.y += radius;
   col_bbox.max.z += radius;
   test_rad = radius;
   col_hit_frm = NULL;
   col_best_dist_2 = 1e16f;
   ray_flags = flags;
   col_callback = cb;
   col_cb_result = COLL_OK;
   cd_cb_user = NULL;
   col_scn = (I3D_scene*)this;
                              //bug: with TCF_EXCLUDE_FRAME col_skip_visual keeps the value of the last test
   if(flags & TCF_EXCLUDE_FRAME)
      col_excl_frame = special_frm;
   else{
      col_skip_visual = special_frm;
      col_excl_frame = NULL;
   }
   TestColSphereFrame(primary_sector);
   if(flags & TCF_EXTRA_SECTOR_2)
      TestColSphereFrame(extra_sectors[1]);
   if(flags & TCF_EXTRA_SECTOR_3)
      TestColSphereFrame(extra_sectors[2]);
   if(col_hit_frm && hit_pos)
      *hit_pos = col_found_point;
   return col_hit_frm;
}

//----------------------------
                              //test the moving sphere against frm's hierarchy: skip it if the move misses its
                              // hierarchy sphere, test its visual if the move's box and sphere hit the visual's
                              // ones, then the children
                              //does the moving sphere hit the visual's sphere bs (as TestColSphereBSphere, other
                              // form; name is ours)
static inline bool TestColSphereVisualBSphere(const I3D_bsphere &bs){
   float radius = test_rad + bs.radius;
   float d = (bs.pos - tc_orig).Dot(c_dir);
   if(d < -radius && d > curr_col_dir_len + radius)
      return false;
   S_vector diff = c_dir * d + tc_orig - bs.pos;
   return (diff.Magnitude2() < radius * radius);
}

// LS3DF 0x10012140
void __fastcall TestColSphereFrame(I3D_frame *frm){
   if(frm == col_excl_frame)
      return;
   if(!(frm->frm_flags & FRMF_ON) && !(ray_flags & TCF_INVISIBLE))
      return;
   const I3D_bsphere &hr_bs = frm->GetHRBoundVolW().bsphere;
   if(hr_bs.radius > 0.0f){
      if(!TestColSphereBSphere(hr_bs))
         return;
   }else{
                              //sectors are always entered
      if(frm->GetType() != FRAME_SECTOR)
         return;
   }
   I3D_FRAME_TYPE frm_type = frm->GetType();
   if(frm_type == FRAME_VISUAL && frm != col_skip_visual){
      I3D_visual *vis = (I3D_visual*)frm;
      const I3D_bvolume &bvol = vis->GetBoundVolW();
      if(TestColSphereBBox(bvol.bbox)){

            if(TestColSphereVisualBSphere(bvol.bsphere) &&
               (!(vis->vis_flags & VISF_1000) || !(ray_flags & TCF_SKIP_VISF_1000))){
               switch(vis->visual_type){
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
   for(I3D_frame *child = frm->first_child; child && !c_stop && col_cb_result != COLL_DONE;
      child = child->next_sibling)
      TestColSphereFrame(child);
}

//----------------------------
                              //invented (todo): inline weight, costs a caller 43 or more of its inline budget and makes
                              // no code (docs/codegen.md, "Inlining")
static inline void InlinePad(){
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
}

//----------------------------
                              //test the moving sphere against the faces of one visual (in the space of its
                              // geometry): first the sphere at the start touching a face, then the sphere hitting
                              // a face's plane on its way; a point out of the face counts if it is near an edge;
                              // keeps the nearest hit in col_hit_...
// LS3DF 0x10012520
void __fastcall TestColSphereFaces(I3D_visual *vis){
   S_vector loc_from, loc_to;    //the move in the space of the geometry
   float loc_radius;
   S_vector dir;                 //direction of the move (unused), then of the edges in the touching test
   InlinePad(); InlinePad(); InlinePad();
   S_matrix m;                  //billboard: world space -> geometry space
   const S_matrix *m_inv;        //world space -> geometry space
   if(vis->vis_flags & VISF_0040){
      loc_from = tc_orig;
      loc_to = ct_dest;
      loc_radius = test_rad;
   }else{
      if(vis->visual_type == I3D_VISUAL_BILLBOARD){
         I3D_billboard *bb = (I3D_billboard*)vis;
                              //case order: c2's symbol numbers (LS3DF's operand order of m(0) *= sc.x)
         switch(bb->bbrd_mode){
         case BBRD_MODE_CAMERA_LOCAL:
            {
                              //turned to the move, the local rotation is not used
               m.Identity();
               m.SetDir3(S_vector(-c_dir.x, -c_dir.y, -c_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector up = m(1);
               (S_vector&)m.m[0] *= bb->scale.x;
               (S_vector&)m.m[1] = m(2) * bb->scale.y;
               (S_vector&)m.m[2] = up * bb->scale.z;
               m(3) = bb->GetMatrix()(3);
            }
            break;
         case BBRD_MODE_CAMERA:
            {
                              //as ProductBillMatrix, with the move as the camera
               m.Identity();
               m.SetDir3(S_vector(-c_dir.x, -c_dir.y, -c_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector sc = bb->GetWorldScaleVector();
               S_vector up = m(1);
               m(0) *= sc.x;
               m(1) = m(2) * sc.y;
               m(2) = up * sc.z;
               const S_vector &world_pos = bb->GetMatrix()(3);
               m(3) = world_pos;
            }
            break;
         default:
            bb->ProductBillMatrix(tc_orig, &m);
         }
         S_matrix m_world = m;
         m.Inverse(m_world);
         m_inv = &m;
      }else
         m_inv = &vis->GetInvGeoMatrix();
      loc_from = tc_orig * *m_inv;
      loc_to = ct_dest * *m_inv;
                              //unused (LS3D and LS3DF keep its first test as a dead store)
      dir.SetNormalized(loc_to - loc_from);
      loc_radius = test_rad / m_inv->GetUScale();
   }
   float radius_2 = loc_radius * loc_radius;
                              //bug: also for mirrors (their scene pointer is at the place of mesh)
   if(!((I3D_object*)vis)->mesh)
      return;
   I3D_mesh_level *level = ((I3D_object*)vis)->mesh->lods[(vis == curr_col_lod_frame) ? col_lod_frame_lod : curr_ct_lod];
   if(!level)
      return;
                              //positions of the vertices
   const BYTE *verts;
   int stride;
   if(vis->visual_type == I3D_VISUAL_SINGLEMESH || vis->visual_type == I3D_VISUAL_SINGLEMORPH){
      verts = (const BYTE*)((I3D_singlemesh*)vis)->GetVertices(vis == curr_col_lod_frame ? col_lod_frame_lod : curr_ct_lod);
      stride = sizeof(POS_NORM);
   }else{
      verts = (const BYTE*)level->LockVertices(MESH_LOCK_READONLY);
      stride = sizeof(I3D_vertex_mesh);
   }
   if(!verts)
      return;
   float best_t = 1e16f;         //nearest hit as a part of the move (0 = the sphere touches at the start)
   bool done = false;            //TCF_ANY_FACE: a face was hit
   for(I3D_face_group *fg = level->fgroups; fg; fg = fg->GetNextFGroup()){
      int num_faces = fg->GetNumFaces();
      const I3D_triface *face = fg->GetFaces();
      for(int i = num_faces; i > 0; face++, i--){
         const S_vector &v0 = *(const S_vector*)(verts + face->vertex[0] * stride);
         const S_vector &v1 = *(const S_vector*)(verts + face->vertex[1] * stride);
         const S_vector &v2 = *(const S_vector*)(verts + face->vertex[2] * stride);
         S_vector normal;
         normal.GetNormal(v0, v1, v2);
         normal.Normalize();
                              //distances of the move's ends from the face's plane
         S_vector from_v0 = loc_from - v0, to_v0 = loc_to - v0;
         float d_from = from_v0.Dot(normal);
         float d_to = to_v0.Dot(normal);
         float t;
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
               S_vector e2;
               e2 = v2 - v0;
               float dot11 = e1.Dot(e1);
               float dot12 = e1.Dot(e2);
               float dot22 = e2.Dot(e2);
               float d1 = (p - v0).Dot(e1);
               float d2 = (p - v0).Dot(e2);
               float u = d1 * dot22 - d2 * dot12;
               float v = d2 * dot11 - d1 * dot12;
               if(u >= 0.0 && v >= 0.0 && u + v <= (float)fabs(dot22 * dot11 - dot12 * dot12)){
                  best_t = 0.0f;
                  col_touch_pos = p;
                  if(ray_flags & TCF_ANY_FACE){
                     done = true;
                     break;
                  }
               }else{
                              //nearest points on the edges v0-v1, v2-v1, v0-v2 (bug: points before the
                              // start of an edge count too)
                  dir.SetNormalized(v1 - v0);
                  t = dir.Dot(p - v0);
                  S_vector q = v0 + dir * t;
                  float dist_2 = (p - q).Magnitude2();
                  if((v1 - v0).Magnitude2() >= t * t && dist_2 <= radius_2){
                     best_t = 0.0f;
                     col_touch_pos = q;
                     if(ray_flags & TCF_ANY_FACE){
                        done = true;
                        break;
                     }
                  }else{
                     dir.SetNormalized(v1 - v2);
                     t = dir.Dot(p - v2);
                     q = v2 + dir * t;
                     dist_2 = (p - q).Magnitude2();
                     if((v1 - v2).Magnitude2() >= t * t && dist_2 <= radius_2){
                        best_t = 0.0f;
                        col_touch_pos = q;
                        if(ray_flags & TCF_ANY_FACE){
                           done = true;
                           break;
                        }
                     }else{
                        dir.SetNormalized(v2 - v0);
                        t = dir.Dot(p - v0);
                        q = v0 + dir * t;
                        dist_2 = (p - q).Magnitude2();
                        if((v0 - v2).Magnitude2() >= t * t && dist_2 <= radius_2){
                           best_t = 0.0f;
                           col_touch_pos = q;
                           if(ray_flags & TCF_ANY_FACE){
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
            S_vector pos;
            pos = loc_from * (1.0f - move_t) + loc_to * move_t;
            S_vector p = pos - normal * loc_radius;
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
               if(u >= 0.0 && v >= 0.0 && u + v <= (float)fabs(dot22 * dot11 - dot12 * dot12)){
                  if(best_t > move_t){
                     best_t = move_t;
                     col_touch_pos = p;
                     if(ray_flags & TCF_ANY_FACE){
                        done = true;
                        break;
                     }
                  }
               }else{
                              //nearest points on the edges, as above
                  S_vector dir;
                  dir.SetNormalized(v1 - v0);
                  t = dir.Dot(p - v0);
                  S_vector q = v0 + dir * t;
                  float dist_2 = (p - q).Magnitude2();
                              //edge before t squared in place: t stays on the FPU stack for the compare
                              // (Dot, not Magnitude2: LS3DF's order of the sum)
                  S_vector e = v1 - v0;
                  t *= t;
                  if(e.Dot(e) >= t && dist_2 <= radius_2){
                     if(best_t > move_t){
                        best_t = move_t;
                        col_touch_pos = q;
                        if(ray_flags & TCF_ANY_FACE){
                           done = true;
                           break;
                        }
                     }
                  }else{
                     dir.SetNormalized(v1 - v2);
                     t = dir.Dot(p - v2);
                     q = v2 + dir * t;
                     dist_2 = (p - q).Magnitude2();
                              //t squared in place (LS3DF stores t * t to t's stack slot)
                     t *= t;
                     if(t <= (v1 - v2).Magnitude2() && dist_2 <= radius_2){
                        if(best_t > move_t){
                           best_t = move_t;
                           col_touch_pos = q;
                           if(ray_flags & TCF_ANY_FACE){
                              done = true;
                              break;
                           }
                        }
                     }else{
                        dir.SetNormalized(v2 - v0);
                        t = dir.Dot(p - v0);
                        q = v0 + dir * t;
                        dist_2 = (p - q).Magnitude2();
                        t *= t;
                        if(t <= (v0 - v2).Magnitude2() && dist_2 <= radius_2 && best_t > move_t){
                           best_t = move_t;
                           col_touch_pos = q;
                           if(ray_flags & TCF_ANY_FACE){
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
      col_touch_pos = col_touch_pos * *m_inv;
   float dist_2 = (col_touch_pos - tc_orig).Magnitude2();
   if(col_callback && (col_cb_result = (*col_callback)(zero_vec, (float)sqrt(dist_2), vis, cd_cb_user)) >= COLL_IGNORE)
      return;
   if(col_best_dist_2 > dist_2){
      col_best_dist_2 = dist_2;
      col_found_point = col_touch_pos;
      col_hit_frm = vis;
   }
}

//----------------------------

// LS3DF 0x10014aa0
I3D_frame *I3D_scene::TestColSphereHierarchy(const S_vector &from, const S_vector &dir, float radius, I3D_frame *frm,
   unsigned int flags, S_vector *hit_pos, I3D_frame *special_frm, COLL_ENUMPROC *cb) const{

   tc_orig = from;
   c_dir.SetNormalized(dir);
   curr_col_dir_len = (float)sqrt(ct_dir_len_2 = dir.Square());
   ct_dest = from + dir;
                              //bug: the box is not larger by the radius across the move
   col_bbox.min = from - c_dir * radius;
   col_bbox.max = col_bbox.min;
   col_bbox.Absorb(ct_dest + c_dir * radius);
   test_rad = radius;
   col_hit_frm = NULL;
   col_best_dist_2 = 1e16f;
   ray_flags = flags;
   col_callback = cb;
   col_cb_result = COLL_OK;
   cd_cb_user = NULL;
   col_scn = (I3D_scene*)this;
   if(flags & TCF_EXCLUDE_FRAME)
      col_excl_frame = special_frm;
   else{
      col_skip_visual = special_frm;
      col_excl_frame = NULL;
   }
   TestColSphereFrame(frm);
   if(col_hit_frm && hit_pos)
      *hit_pos = col_found_point;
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

// LS3DF 0x10014e50
I3D_frame *I3D_scene::TestColSphereVisual(const S_vector &from, const S_vector &dir, float radius, I3D_visual *vis,
   unsigned int flags, S_vector *hit_pos) const{

   tc_orig = from;
   c_dir.SetNormalized(dir);
   curr_col_dir_len = (float)sqrt(ct_dir_len_2 = dir.Square());
   ct_dest = from + dir;
                              //bug: the box is not larger by the radius across the move
   col_bbox.min = from - c_dir * radius;
   col_bbox.max = col_bbox.min;
   const S_vector &radius_dir = c_dir * radius;
   col_bbox.Absorb(ct_dest + radius_dir);
   test_rad = radius;
   col_hit_frm = NULL;
   col_best_dist_2 = 1e16f;
   ray_flags = flags;
   col_callback = NULL;
   col_cb_result = COLL_OK;
   cd_cb_user = NULL;
   col_scn = (I3D_scene*)this;
   if(!(vis->frm_flags & FRMF_ON) && !(flags & TCF_INVISIBLE))
      return NULL;
   const I3D_bvolume &bvol = vis->GetBoundVolW();
   if(TestColSphereBBox(bvol.bbox) && TestColSphereBSphere(bvol.bsphere) &&
      (!(vis->vis_flags & VISF_1000) || !(ray_flags & TCF_SKIP_VISF_1000))){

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
      *hit_pos = col_found_point;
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
