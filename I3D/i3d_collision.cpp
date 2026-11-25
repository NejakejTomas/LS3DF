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
   col_hit_frm = vis;
   col_stop = true;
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
   float first_t, side_t;     //t of the first side (own variable in LS3DF), of the others
   if(dir.z != 0.0f && (first_t = (bbox_min.z - from.z) / dir.z) >= 0.0f){
      S_vector p = from + dir * first_t;
      if(p.x >= bbox_min.x && p.x <= bbox_max.x && p.y >= bbox_min.y && p.y <= bbox_max.y){
         t = first_t;
         normal = S_vector(0.0f, 0.0f, 1.0f);
      }
   }
   if(dir.y != 0.0f && (side_t = (b_y - from.y) / dir.y) >= 0.0f){
      S_vector p = from + dir * side_t;
      if(p.z >= bbox_min.z && p.z <= bbox_max.z && p.x >= bbox_min.x && p.x <= bbox_max.x && t > side_t){
         t = side_t;
         normal = S_vector(0.0f, 1.0f, 0.0f);
      }
   }
   if(dir.x != 0.0f && (side_t = (b_x - from.x) / dir.x) >= 0.0f){
      S_vector p = from + dir * side_t;
      if(p.z >= bbox_min.z && p.z <= bbox_max.z && p.y >= bbox_min.y && p.y <= bbox_max.y && t > side_t){
         t = side_t;
         normal = S_vector(1.0f, 0.0f, 0.0f);
      }
   }
   b_x = bbox_max.x;
   b_y = bbox_max.y;
   b_z = bbox_max.z;
   if(dir.x != 0.0f && (side_t = (bbox_max.x - from.x) / dir.x) >= 0.0f){
      S_vector p = from + dir * side_t;
      if(p.z >= bbox_min.z && p.z <= b_z && p.y >= bbox_min.y && p.y <= bbox_max.y && t > side_t){
         t = side_t;
         normal = S_vector(1.0f, 0.0f, 0.0f);
      }
   }
   if(dir.y != 0.0f && (side_t = (b_y - from.y) / dir.y) >= 0.0f){
      S_vector p = from + dir * side_t;
      if(p.z >= bbox_min.z && p.z <= bbox_max.z && p.x >= bbox_min.x && p.x <= bbox_max.x && t > side_t){
         t = side_t;
         normal = S_vector(0.0f, 1.0f, 0.0f);
      }
   }
   if(dir.z != 0.0f && (side_t = (b_z - from.z) / dir.z) >= 0.0f){
      S_vector p = from + dir * side_t;
      if(p.x >= bbox_min.x && p.x <= bbox_max.x && p.y >= bbox_min.y && p.y <= bbox_max.y && t > side_t){
         t = side_t;
         normal = S_vector(0.0f, 0.0f, 1.0f);
      }
   }
   return t;
}

//----------------------------
                              //vertex indices of the face of the nearest hit (name ours; a helper in place of three
                              // stores: its own cost and call site decide the inlining of the rest)
static inline void SetHitFace(const I3D_triface *face){
   col_hit_face[0] = face->vertex[0];
   col_hit_face[1] = face->vertex[1];
   col_hit_face[2] = face->vertex[2];
}

//----------------------------
                              //test the ray against one visual: its bounding box, then (without TCF_BOX_ONLY) the
                              // faces of the mirror or of the mesh's level of detail; keeps the nearest hit in
                              // col_hit_...
                              //not 100% (2515 of 2625 instructions; 2599 with stack offsets ignored, 2613 with
                              // registers ignored too; these two count 6 calls/constants as different whose
                              // relocations try_function.py doesn't resolve; 150 of 168 slot groups; size 11088
                              // of 11039 bytes). Solved, keep:
                              // - from a fuzz result (2237 -> 2463), each kept form lost 8 to 502 instructions when
                              //   put back (docs/history.md, 2026-11-22): TestColRayBBox takes bbox_min and
                              //   bbox_max as two references and uses b_z in the max-x side test; t is reused as
                              //   the squared distance; det is a local of each loop body (all three share one slot
                              //   with inv_det, b_y, face_dist_2 in LS3DF); the mirror recomputes the dot
                              //   (e1.Dot(pvec) in the u test, written out in 1 / det) and compares det twice (a
                              //   weight point LS3DF's det has more, found with a model of c2's slot sort; see
                              //   docs/history.md, 2026-11-22: weight solver); the 1-sided loop has face++ in an
                              //   else part, not a continue;
                              //   SetHitFace() helper; named sqrt float and ray_back vector; cast row `up`; the
                              //   mirror's pvec and the 1-sided loop's e1 declared and assigned apart (a counted
                              //   reference more on the local: found with a slot weight model);
                              //   hit_face is stored in both parts of the mirror's if/else. Odd (todo): the second
                              //   det compare of the mirror, the 2 pads in the 1-sided transparent case, the
                              //   written-out dot and operator- (S_vector(pp.x - v1.x, ...)), the separate stores
                              //   of the else part.
                              // - static, defined before TestColGeoFrame and TestColGeo, and /YX in the build: VC6
                              //   emits TestColGeo, TestColGeoFrame, this function and then the out-of-line
                              //   S_vector copies, as LS3DF; compiled before those copies, loc_dir and loc_from
                              //   count as escaped (docs/codegen.md, "A precompiled header").
                              // - face++ before every continue and at the end of the body, no step in the for
                              //   header (a guess; LS3DF steps face at each continue site and shares only the
                              //   counter step). It gives the block order and the mirror loop's registers.
                              // - S_matrix::Invert() (inline): one slot for the 3 matrix copies, as LS3DF's
                              //   [esp+3A0h] (m.Inverse(S_matrix(m)) here: one slot each).
                              // - Slots seen in LS3DF: the box corner as 3 floats, the first side test with its
                              //   own variable, uv0/uv1/uv2 as S_vector (12-byte slots, z unused), one hit_pos
                              //   per material block (an escaped local gets references at every call of its
                              //   block; at the loop top it is too heavy, per callback block 4 slots); m declared
                              //   in the else block where it is used (at function scope the calls of the mesh
                              //   loops make it too heavy); the textured texel at the top of its block; num_faces declared in each
                              //   branch (LS3DF stores the two counters in two slots); counter i initialized from
                              //   num_faces (as TestColSphereFaces: LS3DF stores it after GetFaces()), with
                              //   fg->GetMaterial() in the 2-sided test (keeps the inline decisions);
                              //   edge_sum = edge_dir.Sum() (Insanity3D's method).
                              // Open, in the order to solve:
                              // 1. Slot order: about 160 instructions differ only by the stack offset (142 of
                              //    168 slot groups; frame 0x3D0 as LS3DF). The box scalars are in other groups:
                              //    LS3DF has {face, t}, {side_t, level, ...}, {first_t, hit_fgroup, ...}, b_y with
                              //    det, b_x/b_z with num_faces. LS3DF's code counts per slot equal ours, so the
                              //    weights are right and the liveness differs: a search for extra "live together"
                              //    pairs needs about 50, most with side_t and first_t (escaped here through
                              //    S_vector::operator *(const float &)). Likely cause: other locals escaped in
                              //    LS3DF. Dead escape probes (if(0) dbgPrintf("", &x);) on the mirror verts, u,
                              //    face_dist_2 and best_dist_2 together: 2300 exact, 135 slot groups; with
                              //    hit_face instead of best_dist_2: 2326, 133. Find the natural source form
                              //    that escapes these locals.
                              // 2. Mirror loop: LS3DF keeps verts in ecx for the whole iteration (reloaded only on
                              //    the two paths after a call, before the jump to the loop step); ours reloads it
                              //    at the loop top. LS3DF reloads vis (ebp) and hit_face (esi) once at the loop
                              //    exit and uses the registers in the tail (hit_face = NULL is its own
                              //    "xor esi,esi"); ours reads the stack. Not a key problem (raising the keys under
                              //    the debugger changes nothing): c2 cuts these live ranges into other pieces.
                              //    Not it: verts or num_faces read before the if, no verts local, mir instead of
                              //    vis in the loop or the tail, an own hit_face for the mirror, counter copies.
                              //    The mirror verts made escaped (dead probe) gives LS3DF's loop (2606 with stack
                              //    offsets ignored, 2615 shape; c2 then doesn't put verts into the failed set of
                              //    the v2 pick together with vis and hit_face). Still open then: hit_face = NULL in
                              //    esi and the vis/hit_face reloads at the loop exit: c2's first integer split cuts
                              //    hit_face at the col_cb call (its piece starts after it, eax), LS3DF's piece
                              //    starts at the loop exit and crosses the call (esi). Natural det with the probe:
                              //    float det = e1.Dot(pvec); if(e1.Dot(pvec) < 1e-6), u > det, u + v > det,
                              //    1.0f / det (det weight 4 as LS3DF): 2449 exact, 2608 stack, 2617 shape; with
                              //    u > e1.Dot(pvec), the written-out dot and (verts = mir->vertices) in the test:
                              //    2466 / 2609 / 2618, its slot errors are then only the ones of open 1 (best start
                              //    once a natural form for the escaped verts is found: with the probe the natural det
                              //    and bbox_max.z forms give LS3DF's size, docs/history.md 2026-11-24).
                              // 3. Small spots (operand order = symbol numbers, solve last): the texel u2 sums
                              //    (one fxch in each texel block) and the 2-sided dir_w sum; FaceNormal written
                              //    out in the 1-sided loop (its call gives 2 call differences).
// LS3DF 0x1000e780
static void __fastcall TestColGeoVisual(I3D_visual *vis){
   S_vector loc_from, loc_dir;   //the ray in the space of the geometry
   S_matrix bb_matrix;           //world matrix of a billboard (turned to the ray)
   const I3D_bbox *bbox;
   if(vis->vis_flags & VISF_0040){
      loc_dir = col_dir;
      loc_from = col_from;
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
               m.SetDir3(S_vector(-col_dir.x, -col_dir.y, -col_dir.z), S_vector(0.0f, 1.0f, 0.0f));
               S_vector sc = bb->GetWorldScaleVector();
               S_vector up = (const S_vector&)m.m[1];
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
               S_vector ray_back(-col_dir.x, -col_dir.y, -col_dir.z);
               m.SetDir3(ray_back, S_vector(0.0f, 1.0f, 0.0f));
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
               bb->ProductBillMatrix(col_from, &m);
               bb_matrix = m;
               m.Invert();
            }
         }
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
   S_vector normal;
   float t = TestColRayBBox((*bbox).min, (*bbox).max, loc_from, loc_dir, normal);
   t = t * t;                    //t is the squared distance (reused: a separate local gave 8 fewer)
   if(vis->GetVisFlags() & VISF_0040)
      t = loc_dir.Square() * t;
   if(!(col_flags & TCF_RAY) && col_dir_len_2 < t)
      return;
   if(!(col_flags & TCF_IGNORE_NEARER) && col_hit_dist_2 < t)
      return;
   if(col_flags & TCF_BOX_ONLY){
      if(col_cb && (col_cb_result = (*col_cb)(normal, (float)sqrt(t), vis, col_cb_user)) >= COLL_IGNORE)
         return;
      if(col_hit_dist_2 > t){
         col_hit_dist_2 = t;
         col_hit_frm = vis;
         col_hit_face[0] = col_hit_face[1] = col_hit_face[2] = 0;
         col_hit_fgroup = NULL;
                              //bug: rotated to world space here and again by TestColGeo (not by
                              // TestColHierarchy)
         if(vis->vis_flags & VISF_0040)
            col_hit_normal = normal;
         else
            col_hit_normal = normal.RotateByMatrix(vis->GetMatrix());
      }
      return;
   }
                              //faces (Moeller-Trumbore); distances are measured in world space
   const S_matrix &geo = (vis->GetVisualType() != I3D_VISUAL_BILLBOARD) ? vis->GetGeoMatrix() : bb_matrix;
   float best_dist_2 = 1e16f;    //nearest face hit of the visual
   bool front = true;            //false: a nearest hit was on the back side of a 2-sided face
   I3D_face_group *hit_fgroup = NULL;
   const I3D_triface *hit_face = NULL;
   if(vis->visual_type == I3D_VISUAL_MIRROR){
      I3D_mirror *mir = (I3D_mirror*)vis;
      if(mir->num_vertices && mir->num_faces && mir->vertices){
                              //copies after the test: LS3DF stores num_faces only at the loop entry
         int num_faces = mir->num_faces;
         const S_vector *verts = mir->vertices;
         const I3D_triface *face = mir->faces;
         for(; num_faces > 0; num_faces--){
            const S_vector &v0 = verts[face->vertex[0]];
            const S_vector &v1 = verts[face->vertex[1]];
            const S_vector &v2 = verts[face->vertex[2]];
            S_vector e1 = v1 - v0;
            S_vector e2 = v2 - v0;
            S_vector pvec;
            pvec = loc_dir.Cross(e2);
            float det = e1.Dot(pvec);
                              //the second compare is not LS3DF's (+72 exact instructions, 48 bytes): with the dot
                              // written again its temporary (weight 4) stands in for LS3DF's spill of verts (slot
                              // 0x7C with the 2-sided u2), which ours doesn't make (verts register pieces, open 2)
            if(det < 1e-6 && det < 1e-6)
               { face++; continue; }
            S_vector tvec = loc_from - v0;
            float u = tvec.Dot(pvec);
            if(u < 0.0 || u > e1.Dot(pvec))
               { face++; continue; }
            S_vector qvec = tvec.Cross(e1);
            float v = loc_dir.Dot(qvec);
            if(v < 0.0 || u + v > det)
               { face++; continue; }
            float face_t = e2.Dot(qvec);
            if(face_t < 0.0f)
               { face++; continue; }
                              //Dot written out: a call gives other inlining (2 call differences), this is its cost
            face_t = (1.0f / (e1[0] * pvec.x + e1[1] * pvec.y + e1[2] * pvec.z)) * face_t;
            S_vector dir_w = (loc_from + loc_dir * face_t - loc_from).RotateByMatrix(geo);
            float face_dist_2 = dir_w.Square();
            if(!(col_flags & TCF_RAY) && col_dir_len_2 < face_dist_2)
               { face++; continue; }
            if(col_texel_cb){
               if(SolidHit(vis))
                  return;
            }else
            if(FirstHit(vis))
               return;
            if(best_dist_2 > face_dist_2){
               best_dist_2 = face_dist_2;
               if(col_normal_out || col_cb){
                  normal.GetNormal(v0, v1, v2);
                  hit_face = face;
               }else
                  hit_face = face;
               if(col_flags & TCF_ANY_FACE)
                  break;
            }
            face++;
         }
         if(best_dist_2 >= 1e16 || (!(col_flags & TCF_RAY) && col_dir_len_2 < best_dist_2))
            return;
         if(col_cb){
            float dist = (float)sqrt(best_dist_2);
            col_cb_result = (*col_cb)(normal.RotateByMatrix(geo), dist, vis, col_cb_user);
            if(col_cb_result >= COLL_IGNORE)
               return;
         }
         if(col_hit_dist_2 > best_dist_2){
            col_hit_dist_2 = !front ? best_dist_2 + .001f : best_dist_2;
            col_hit_frm = vis;
            col_hit_normal = normal;
            SetHitFace(hit_face);
            col_hit_fgroup = hit_fgroup;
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
         I3D_singlemesh *smesh = (I3D_singlemesh*)vis;
         verts = (const BYTE*)smesh->GetVertices((vis == col_lod_frame) ? col_lod_frame_lod : col_lod);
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
         if((col_flags & TCF_FORCE2SIDE) || (fg->GetMaterial() && (fg->GetMaterial()->mat_flags & MATF_2SIDED))){
                                       //2-sided faces
            int num_faces = fg->GetNumFaces();
            face = fg->GetFaces();
            for(int i = num_faces; i > 0; i--){
               const S_vector &v0 = *(const S_vector*)(verts + face->vertex[0] * stride);
               const S_vector &v1 = *(const S_vector*)(verts + face->vertex[1] * stride);
               const S_vector &v2 = *(const S_vector*)(verts + face->vertex[2] * stride);
               S_vector e1 = v1 - v0;
               S_vector e2 = v2 - v0;
               S_vector pvec = loc_dir.Cross(e2);
               float det = e1.Dot(pvec);
               if(det > -1e-6 && det < 1e-6)
                  { face++; continue; }
               float inv_det = 1.0f / det;
               S_vector tvec = loc_from - v0;
               float u = tvec.Dot(pvec) * inv_det;
               if(u < 0.0 || u > 1.0)
                  { face++; continue; }
               S_vector qvec = tvec.Cross(e1);
               float v = loc_dir.Dot(qvec) * inv_det;
               if(v < 0.0 || u + v > 1.0)
                  { face++; continue; }
               float face_t = e2.Dot(qvec) * inv_det;
               if(face_t < 0.0f)
                  { face++; continue; }
               S_vector dir_w = ((loc_from + loc_dir * face_t) - loc_from).RotateByMatrix(geo);
               float face_dist_2 = dir_w.Square();
               if(!(col_flags & TCF_RAY) && col_dir_len_2 < face_dist_2)
                  { face++; continue; }
               if(col_texel_cb){
                  if(fg->GetMaterial() && !((!fg->GetMaterial()->texture || !fg->GetMaterial()->texture->pixels) && IsAbsMrgZero(fg->GetMaterial()->alpha - 1.0f)) &&
                     !(fg->GetMaterial()->texture && fg->GetMaterial()->mat_flags <= MATF_2SIDED && IsAbsMrgZero(fg->GetMaterial()->alpha - 1.0f))){
                     S_vector hit_pos;       //bug: never set
                     if(fg->material->texture){
                        S_col_texel texel;
                              //texture coordinates of the hit: from the line v0 - hit to the edge v1 - v2
                        const I3D_vertex_mesh *mverts = (const I3D_vertex_mesh*)level->vertices.vbuf->m_Lock(level->vertices.base_index, 0);
                        S_vector uv0(mverts[face->vertex[0]].u, mverts[face->vertex[0]].v, 0.0f);
                        S_vector uv1(mverts[face->vertex[1]].u, mverts[face->vertex[1]].v, 0.0f);
                        S_vector uv2(mverts[face->vertex[2]].u, mverts[face->vertex[2]].v, 0.0f);
                        S_vector edge_dir = v2 - v1;
                        S_vector p_dir = (loc_from + loc_dir * face_t) - v0;
                        float u1, u2;
                        LineLineIntersect(v0, p_dir, v1, edge_dir, u1, u2);
                        if(!IsAbsMrgZero(u1)){
                           S_vector pp = v0 + p_dir * u1;
                           float edge_sum = edge_dir.Sum();
                           if(!IsAbsMrgZero(edge_sum)){
                              S_vector d = S_vector(pp.x - v1.x, pp.y - v1.y, pp.z - v1.z);
                              u2 = (d.x + d.z + d.y) / edge_sum;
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
                              int texel_result = (*col_texel_cb)(hit_pos, face_t, vis, col_cb_user, &texel);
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
                        int texel_result = (*col_texel_cb)(hit_pos, face_t, vis, col_cb_user, &texel);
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
                  if(col_normal_out || col_cb){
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
                  if(col_flags & TCF_ANY_FACE){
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
               const S_vector &v0 = *(const S_vector*)(verts + face->vertex[0] * stride);
               const S_vector &v1 = *(const S_vector*)(verts + face->vertex[1] * stride);
               const S_vector &v2 = *(const S_vector*)(verts + face->vertex[2] * stride);
               S_vector e1;
               e1 = v1 - v0;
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
               if(!(v < 0.0 || u + v > det)){
               float face_t = e2.Dot(qvec);
               if(!(face_t < 0.0f))
                  {}else{ face++; continue; }
               face_t = (1.0f / det) * face_t;
               S_vector dir_w = (loc_from + loc_dir * face_t - loc_from).RotateByMatrix(geo);
               float face_dist_2 = dir_w.Square();
               if(!(col_flags & TCF_RAY) && col_dir_len_2 < face_dist_2)
                  { face++; continue; }
               if(col_texel_cb){
                  if(fg->GetMaterial() && !((!fg->GetMaterial()->texture || !fg->GetMaterial()->texture->pixels) && IsAbsMrgZero(fg->GetMaterial()->alpha - 1.0f)) &&
                     !(fg->GetMaterial()->texture && fg->GetMaterial()->mat_flags <= MATF_2SIDED && IsAbsMrgZero(fg->GetMaterial()->alpha - 1.0f))){
                     S_vector hit_pos;       //bug: never set
                     if(fg->material->texture){
                        S_col_texel texel;
                              //texture coordinates of the hit: from the line v0 - hit to the edge v1 - v2
                        const I3D_vertex_mesh *mverts = (const I3D_vertex_mesh*)level->vertices.vbuf->m_Lock(level->vertices.base_index, 0);
                        S_vector uv0(mverts[face->vertex[0]].u, mverts[face->vertex[0]].v, 0.0f);
                        S_vector uv1(mverts[face->vertex[1]].u, mverts[face->vertex[1]].v, 0.0f);
                        S_vector uv2(mverts[face->vertex[2]].u, mverts[face->vertex[2]].v, 0.0f);
                        S_vector edge_dir = v2 - v1;
                        S_vector p_dir = (loc_from + loc_dir * face_t) - v0;
                        float u1, u2;
                        LineLineIntersect(v0, p_dir, v1, edge_dir, u1, u2);
                        if(!IsAbsMrgZero(u1)){
                           S_vector pp = v0 + p_dir * u1;
                           float edge_sum = edge_dir.Sum();
                           if(!IsAbsMrgZero(edge_sum)){
                              S_vector d = S_vector(pp.x - v1.x, pp.y - v1.y, pp.z - v1.z);
                              u2 = (d.Sum()) / edge_sum;   //the parentheses are inline weight (without: 2 call differences)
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
                              int texel_result = (*col_texel_cb)(hit_pos, face_t, vis, col_cb_user, &texel);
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
                        int texel_result = (*col_texel_cb)(hit_pos, face_t, vis, col_cb_user, &texel);
                        switch(texel_result){
                        case COL_TEXEL_SOLID_END:
                           if(SolidHit(vis))
                              return;
                           break;
                        case COL_TEXEL_TRANSPARENT:
                                       //2 or more pads: the inline weight LS3DF's code has here (fewer: 2 call
                                       // differences; 5 were needed before the second det compare of the mirror). Not
                                       // LS3DF's source (todo: the natural form of this weight)
                           { face++;
                           ((void)0);
                           ((void)0);
                           continue; }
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
                  best_dist_2 = face_dist_2;
                  if(col_normal_out || col_cb){
                              //FaceNormal written out: its call gives other code here (todo)
                     S_vector a = (v2 - v1) * 10000.0f, b = (v0 - v1) * 10000.0f;
                     normal.x = a.y * b.z - a.z * b.y;
                     normal.y = a.z * b.x - a.x * b.z;
                     normal.z = a.x * b.y - a.y * b.x;
                  }
                  hit_face = face;
                  hit_fgroup = fg;
                  if(col_flags & TCF_ANY_FACE){
                     done = true;
                     break;
                  }
               }
               face++;
               }else{
                  face++;
               }
            }
         }
         if(done)
            break;
      }
      level->UnlockVertices();
      if(best_dist_2 >= 1e16 || (!(col_flags & TCF_RAY) && col_dir_len_2 < best_dist_2))
         return;
      if(col_cb){
         col_cb_result = (*col_cb)(normal.RotateByMatrix(geo), (float)sqrt(best_dist_2), vis, col_cb_user);
         if(col_cb_result >= COLL_IGNORE)
            return;
      }
      if(col_hit_dist_2 > best_dist_2){
                                 //a hit on a back side is a bit farther than a front hit at the same place
         col_hit_dist_2 = !front ? best_dist_2 + .001f : best_dist_2;
         col_hit_frm = vis;
         col_hit_normal = normal;
         SetHitFace(hit_face);
         col_hit_fgroup = hit_fgroup;
      }
   }
}

//----------------------------
                              //can the ray hit the box bb_min - bb_max (name ours; inline: LS3DF calls the S_vector
                              // operators in it out of line, as an inlined body gets only the rest of the inline
                              // budget)
inline bool TestColGeoBBox(const S_vector &bb_min, const S_vector &bb_max){
   if(col_from.x >= bb_min.x && col_from.x <= bb_max.x &&
      col_from.y >= bb_min.y && col_from.y <= bb_max.y &&
      col_from.z >= bb_min.z && col_from.z <= bb_max.z)
      return true;
                              //the line of the ray against the box: separating axes dir x (x, y, z axis)
   S_vector center = (bb_max + bb_min) * .5f;
   S_vector to_center = center - col_from;
   float d = col_dir.x * to_center.x + col_dir.y * to_center.y + col_dir.z * to_center.z;
   S_vector point_on_line = col_from + col_dir * d;
   S_vector diff = center - point_on_line;
   S_vector half_size = (bb_max - bb_min) * .5f;
   float rhs = half_size.y * (float)fabs(col_dir.z) + half_size.z * (float)fabs(col_dir.y);
   if(fabs(col_dir.z * diff.y - diff.z * col_dir.y) > rhs)
      return false;
   rhs = half_size.x * (float)fabs(col_dir.z) + half_size.z * (float)fabs(col_dir.x);
   if(fabs(diff.z * col_dir.x - diff.x * col_dir.z) > rhs)
      return false;
   rhs = half_size.x * (float)fabs(col_dir.y) + half_size.y * (float)fabs(col_dir.x);
   if(fabs(diff.x * col_dir.y - col_dir.x * diff.y) > rhs)
      return false;
   return true;
}

//----------------------------
                              //does the ray hit sphere bs (name ours; inline as TestColGeoBBox; Insanity3D's
                              // pickBSphereTest)
inline bool TestColGeoBSphere(const I3D_bsphere &bs){
   float u = (bs.pos - col_from).Dot(col_dir);
   if(u < -bs.radius)
      return false;
   if(!(col_flags & TCF_RAY) && u > col_dir_len + bs.radius)
      return false;
   S_vector point_on_line = col_from + col_dir * u;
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
   if(frm == col_skip_frame)
      return;
   if(!(frm->frm_flags & FRMF_ON) && !(col_flags & TCF_INVISIBLE))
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
      if(TestColGeoBSphere(vis->GetBoundVolW().bsphere) && (!(vis->vis_flags & VISF_1000) || !(col_flags & TCF_SKIP_VISF_1000))){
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
   for(I3D_frame *child = frm->first_child; child && !col_stop && col_cb_result != COLL_DONE;
      child = child->next_sibling)
      TestColGeoFrame(child);
}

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
                              //does the moving sphere hit the visual's sphere bs (as TestColSphereBSphere, other
                              // form; name is ours)
static inline bool TestColSphereVisualBSphere(const I3D_bsphere &bs){
   float radius = col_radius + bs.radius;
   float d = (bs.pos - col_from).Dot(col_dir);
   if(d < -radius && d > col_dir_len + radius)
      return false;
   S_vector diff = col_dir * d + col_from - bs.pos;
   return (diff.Magnitude2() < radius * radius);
}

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
   }else{
                              //sectors are always entered
      if(frm->GetType() != FRAME_SECTOR)
         return;
   }
   if(frm->GetType() == FRAME_VISUAL && frm != col_skip_visual){
      I3D_visual *vis = (I3D_visual*)frm;
      const I3D_bvolume &bvol = vis->GetBoundVolW();
      if(TestColSphereBBox(bvol.bbox)){

            if(TestColSphereVisualBSphere(bvol.bsphere) &&
               (!(vis->vis_flags & VISF_1000) || !(col_flags & TCF_SKIP_VISF_1000))){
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
   for(I3D_frame *child = frm->first_child; child && !col_stop && col_cb_result != COLL_DONE;
      child = child->next_sibling)
      TestColSphereFrame(child);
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
                              //invented: inline weight for LS3DF's inline decisions (13 to 17 work)
   assert(true); assert(true); assert(true); assert(true); assert(true);
   assert(true); assert(true); assert(true); assert(true); assert(true);
   assert(true); assert(true); assert(true); assert(true); assert(true);
   assert(true);
   S_matrix m;                  //billboard: world space -> geometry space
   const S_matrix *m_inv;        //world space -> geometry space
   if(vis->vis_flags & VISF_0040){
      loc_from = col_from;
      loc_to = col_to;
      loc_radius = col_radius;
   }else{
      if(vis->visual_type == I3D_VISUAL_BILLBOARD){
         I3D_billboard *bb = (I3D_billboard*)vis;
                              //case order: c2's symbol numbers (LS3DF's operand order of m(0) *= sc.x)
         switch(bb->bbrd_mode){
         case BBRD_MODE_CAMERA_LOCAL:
            {
                              //turned to the move, the local rotation is not used
               m.Identity();
               m.SetDir3(S_vector(-col_dir.x, -col_dir.y, -col_dir.z), S_vector(0.0f, 1.0f, 0.0f));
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
         S_matrix m_world = m;
         m.Inverse(m_world);
         m_inv = &m;
      }else
         m_inv = &vis->GetInvGeoMatrix();
      loc_from = col_from * *m_inv;
      loc_to = col_to * *m_inv;
                              //unused (LS3D and LS3DF keep its first test as a dead store)
      dir.SetNormalized(loc_to - loc_from);
      loc_radius = col_radius / m_inv->GetUScale();
   }
   float radius_2 = loc_radius * loc_radius;
                              //bug: also for mirrors (their scene pointer is at the place of mesh)
   if(!((I3D_object*)vis)->mesh)
      return;
   I3D_mesh_level *level = ((I3D_object*)vis)->mesh->lods[(vis == col_lod_frame) ? col_lod_frame_lod : col_lod];
   if(!level)
      return;
                              //positions of the vertices
   const BYTE *verts;
   int stride;
   if(vis->visual_type == I3D_VISUAL_SINGLEMESH || vis->visual_type == I3D_VISUAL_SINGLEMORPH){
      verts = (const BYTE*)((I3D_singlemesh*)vis)->GetVertices(vis == col_lod_frame ? col_lod_frame_lod : col_lod);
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
                  col_contact = p;
                  if(col_flags & TCF_ANY_FACE){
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
                     col_contact = q;
                     if(col_flags & TCF_ANY_FACE){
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
                        col_contact = q;
                        if(col_flags & TCF_ANY_FACE){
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
                              //t squared in place (LS3DF stores t * t to t's stack slot)
                     t *= t;
                     if(t <= (v1 - v2).Magnitude2() && dist_2 <= radius_2){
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
                        t *= t;
                        if(t <= (v0 - v2).Magnitude2() && dist_2 <= radius_2 && best_t > move_t){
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
   if(col_cb && (col_cb_result = (*col_cb)(zero_vec, (float)sqrt(dist_2), vis, col_cb_user)) >= COLL_IGNORE)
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
   const S_vector &radius_dir = col_dir * radius;
   col_bbox.Absorb(col_to + radius_dir);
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
   const I3D_bvolume &bvol = vis->GetBoundVolW();
   if(TestColSphereBBox(bvol.bbox) && TestColSphereBSphere(bvol.bsphere) &&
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
