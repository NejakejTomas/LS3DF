#include "I3D\I3d_camera.h"
#include "I3D\I3d_scene.h"
#include "IGraph\IGraph.h"
#include <math.h>
#include <string.h>
#include <assert.h>
#include <float.h>

//----------------------------

// LS3DF 0x1000b0c0
I3D_camera::I3D_camera(){
   type = FRAME_CAMERA;
   fov = near_fov = PI * .25f;
   range_n = 1.0f;
   range_f = 1000.0f;
   near_range_n = .01f;
   near_range_f = 20.0f;
   aspect_ratio = (float)pGlobalIGraph->Scrn_sx() / (float)pGlobalIGraph->Scrn_sy();
   scene = NULL;
   curr_sector = NULL;
   orthogonal = false;
   last_change_count = 0;
   last_sector_change_count = 0;
   near_half_x = range_n;
   near_half_y = range_n;
   ortho_scale = 1.0f;
   near_proj_half_x = near_range_n;
   near_proj_half_y = near_range_n;
   frm_flags |= FRMF_08000000;
   UpdateCameraMatrices();
   view_matrix.Identity();
   view_proj = m_proj;
   inv_view_matrix.Identity();
   view_proj_backdrop = m_proj_backdrop;
   view_matrix_backdrop.Identity();
   inv_view_matrix_backdrop.Identity();
   view_proj_near = m_proj_near;
}

//----------------------------

// LS3DF 0x1000b270
I3D_camera::~I3D_camera(){
   if(scene)
      scene->current_camera = NULL;
}

//----------------------------

// LS3DF 0x1000b290
LS3D_RESULT I3D_camera::Duplicate(I3D_frame *const src){
   LS3D_RESULT ir = I3D_frame::Duplicate(src);
   if(I3D_FAIL(ir))
      return ir;
   const I3D_camera *cam = (const I3D_camera*)src;
   if(cam->type == FRAME_CAMERA){
      fov = cam->fov;
      range_n = cam->range_n;
      range_f = cam->range_f;
      near_fov = cam->near_fov;
      near_range_n = cam->near_range_n;
      near_range_f = cam->near_range_f;
      aspect_ratio = cam->aspect_ratio;
      scene = NULL;
      curr_sector = NULL;
      orthogonal = cam->orthogonal;
      ortho_scale = cam->ortho_scale;
      last_change_count = 0;
      last_sector_change_count = 0;
      near_half_x = cam->near_half_x;
      near_half_y = cam->near_half_y;
      frm_flags |= FRMF_08000000;
      view_matrix.Identity();
      inv_view_matrix.Identity();
      m_proj = cam->m_proj;
      view_proj = cam->m_proj;
      view_matrix_backdrop.Identity();
      inv_view_matrix_backdrop.Identity();
      m_proj_backdrop = cam->m_proj_backdrop;
      view_proj_backdrop = cam->m_proj_backdrop;
      m_proj_near = cam->m_proj_near;
   }
   return I3D_OK;
}

//----------------------------

                              //elements are written with S_matrix::operator() (m[0][0] and
                              // m_proj_backdrop directly): it keeps the store order of LS3DF
// LS3DF 0x1000b400
void I3D_camera::UpdateCameraMatrices(){
   memset(&m_proj, 0, sizeof(m_proj));
   if(orthogonal){
      m_proj.m[0][0] = ortho_scale;
      float scale_z = 1.0f / (range_f - range_n);
      m_proj(1, 1) = aspect_ratio * ortho_scale;
      m_proj(2, 2) = scale_z;
      m_proj(3, 2) = -scale_z * range_n;
      m_proj(3, 3) = 1.0f;
      if(scene){
         m_proj_backdrop = m_proj;
         scale_z = 1.0f / (scene->backdrop_range_f - scene->backdrop_range_n);
         m_proj_backdrop.m[2][2] = scale_z;
         m_proj_backdrop.m[3][2] = -scale_z * scene->backdrop_range_n;
      }
      else{
         m_proj_backdrop = m_proj;
         scale_z = 1.0f / (range_f * 1000.0f - range_n * 10.0f);
         m_proj_backdrop.m[2][2] = scale_z;
         m_proj_backdrop.m[3][2] = scale_z * range_n * -10.0f;
      }
      m_proj_near = m_proj;
                              //LS3DF uses the backdrop scale here
      m_proj_near(3, 2) = -scale_z * near_range_n;
      ++change_count;
      return;
   }
   float ctg = (float)(cos(fov * .5f) / sin(fov * .5f));
   float ctg_y = ctg * aspect_ratio;
   m_proj.m[0][0] = ctg;
   m_proj(1, 1) = ctg_y;
   float scale_z = range_f / (range_f - range_n);
   m_proj(2, 2) = scale_z;
   m_proj(2, 3) = 1.0f;
   m_proj(3, 2) = -scale_z * range_n;
   near_half_x = range_n / ctg;
   m_proj_backdrop = m_proj;
   near_half_y = range_n / ctg_y;
   if(scene){
      scale_z = scene->backdrop_range_f / (scene->backdrop_range_f - scene->backdrop_range_n);
      m_proj_backdrop.m[2][2] = scale_z;
      m_proj_backdrop.m[3][2] = -scale_z * scene->backdrop_range_n;
   }else{
      float far_z = range_f * 1000.0f;
      scale_z = far_z / (far_z - range_n * 10.0f);
      m_proj_backdrop.m[2][2] = scale_z;
      m_proj_backdrop.m[3][2] = scale_z * range_n * -10.0f;
   }
   memset(&m_proj_near, 0, sizeof(m_proj_near));
   ctg = (float)(cos(near_fov * .5f) / sin(near_fov * .5f));
   ctg_y = ctg * aspect_ratio;
   m_proj_near.m[0][0] = ctg;
   m_proj_near(1, 1) = ctg_y;
   scale_z = near_range_f / (near_range_f - near_range_n);
   m_proj_near(2, 2) = scale_z;
   m_proj_near(2, 3) = 1.0f;
   m_proj_near(3, 2) = -scale_z * near_range_n;
   ++change_count;
   near_proj_half_x = near_range_n / ctg;
   near_proj_half_y = near_range_n / ctg_y;
}

//----------------------------

// LS3DF 0x1000b690
void I3D_camera::SetFOV(float fov1){
   if(fov1 < .01f || fov1 >= PI){
      fov1 = (fov1 < .01f) ? .01f : PI;
      dbgPrintf("!! Invalid FOV:%f  I3D_camera::SetFOV()  this:0x%x  %s", fov1, this, GetName());
   }
   fov = fov1;
   if(!orthogonal)
      UpdateCameraMatrices();
}

//----------------------------

// LS3DF 0x1000b720
void I3D_camera::SetNearFOV(float fov1){
   if(fov1 < .01f || fov1 >= PI){
      fov1 = (fov1 < .01f) ? .01f : PI;
      dbgPrintf("!! Invalid FOV:%f  I3D_camera::SetNearFOV()  this:0x%x  %s", fov1, this, GetName());
   }
   near_fov = fov1;
   if(!orthogonal)
      UpdateCameraMatrices();
}

//----------------------------

// LS3DF 0x1000b7b0
void I3D_camera::SetRange(float n, float f){
   if(!(fabs(f - n) < .01f || n < .001 || f < .001)){
      range_n = n;
      range_f = f;
      UpdateCameraMatrices();
   }else
      dbgPrintf("!! Invalid range near1:%f  far1:%f I3D_camera::SetRange()  this:0x%x  %s", n, f, this,
         GetName());
}

//----------------------------

// LS3DF 0x1000b840
void I3D_camera::SetNearRange(float n, float f){
   if(!(fabs(f - n) < .01f || n < .001 || f < .001)){
      near_range_n = n;
      near_range_f = f;
      UpdateCameraMatrices();
   }else
      dbgPrintf("!! Invalid range near1:%f  far1:%f I3D_camera::SetNearRange()  this:0x%x  %s", n, f, this,
         GetName());
}

//----------------------------

// LS3DF 0x1000b8d0
void I3D_camera::SetOrthoScale(float scale){
   if(scale < 1e-6)
      dbgPrintf("!! Invalid ortho scale: %f  I3D_camera::SetOrthoScale()  this:0x%x  %s", scale, this, GetName());
   ortho_scale = scale;
   if(orthogonal)
      UpdateCameraMatrices();
}

//----------------------------

// LS3DF 0x1000b930
void I3D_camera::SetOrthogonal(bool b){
   orthogonal = b;
   UpdateCameraMatrices();
}

//----------------------------

// LS3DF 0x1000b950
void I3D_camera::SetAspectRatio(float aspect){
                              //"SetApectRatio" is a typo of the original
   if(aspect < .01 || aspect > 100.0f){
      dbgPrintf("!! Invalid aspect:%f   I3D_camera::SetApectRatio()  this:0x%x  %s", aspect, this, GetName());
      return;
   }
   aspect_ratio = aspect;
   if(!orthogonal)
      UpdateCameraMatrices();
}

//----------------------------

// LS3DF 0x1000b9d0
void I3D_camera::UpdateSector(){
                              //unused (ours): inlined into UpdateV, their symbols give its plane
                              // normalizes LS3DF's square order (guess, todo; docs/codegen.md,
                              // "The same order measured cleanly")
   int unused_0 = 0, unused_1 = 0, unused_2 = 0, unused_3 = 0, unused_4 = 0, unused_5 = 0, unused_6 = 0,
      unused_7 = 0;
   if(scene)
      curr_sector = scene->GetSector((const S_vector&)GetMatrix().m[3], curr_sector);
   else{
      curr_sector = NULL;
                              //LS3DF updates the world matrix here too
      GetMatrix();
   }
}

//----------------------------

                              //S_vector::NormalizeNormal as a free function (name ours): LS3D and LS3DF reach
                              // the plane normals through a parameter (a member gives the reversed order of
                              // the squares); __forceinline as NormalizeNormal (user, 2026-11-03; a body
                              // written out by hand counts for the inline weight; docs/todo-after-matching.md);
                              // sq reused for 1 / length as in NormalizeNormal (one symbol less per plane)
__forceinline void NormalizePlaneNormal(S_vector &v){
   float sq = v.x*v.x + v.y*v.y + v.z*v.z;
   if(fabs(sq - 1.0f) < MRG_ZERO)
      return;
   if(sq < MRG_ZERO){
      if(v.x != 0.0f){
         if(v.x < 0.0f) v.x = -1.0f; else v.x = 1.0f;
      }else if(v.z != 0.0f){
         if(v.z < 0.0f) v.z = -1.0f; else v.z = 1.0f;
      }else{
         if(v.y < 0.0f) v.y = -1.0f; else v.y = 1.0f;
      }
      return;
   }
   sq = 1.0f / (float)sqrt(sq);
   v.x = sq * v.x;
   v.y = sq * v.y;
   v.z = sq * v.z;
}

                              //normalize normal and set n, d to the plane through p (name ours; only
                              // the first near plane uses it: LS3DF calls its Dot, a nested site; the
                              // normalize inside makes it heavy enough for that)
inline void SetPlane(S_frustum_normal &n, float &d, S_vector &normal, const S_vector &p){
                              //unused (ours): symbols after the last perspective plane block; they
                              // give the ortho blocks of UpdateV LS3DF's square order (guess, todo)
   int unused_0 = 0, unused_1 = 0, unused_2 = 0, unused_3 = 0, unused_4 = 0, unused_5 = 0, unused_6 = 0,
      unused_7 = 0, unused_8 = 0, unused_9 = 0;
   NormalizePlaneNormal(normal);
   d = -normal.Dot(p);
   (S_vector&)n = normal;
}

                              //set n, d to the plane of the triangle a, b, c (normalized; name ours);
                              // reference parameters, not frustum indices: LS3DF's scheduling of the
                              // stores; the asserts are ours and give LS3DF's inline weight (15 of them;
                              // docs/todo-after-matching.md); d stored straight from the Dot (pl.d unused)
inline void SetFrustumPlane(S_frustum_normal &n, float &d, const S_vector &a, const S_vector &b,
   const S_vector &c){
   assert(&a != &b && &a != &c && &b != &c);
   assert(a.x != b.x || a.y != b.y || a.z != b.z);
   assert(a.x != c.x || a.y != c.y || a.z != c.z);
   assert(b.x != c.x || b.y != c.y || b.z != c.z);
   assert(_finite(a.x) && _finite(a.y) && _finite(a.z));
   assert(_finite(b.x) && _finite(b.y) && _finite(b.z));
   assert(_finite(c.x) && _finite(c.y) && _finite(c.z));
   assert((void*)&n != (void*)&d);
   S_plane pl;
   pl.normal.GetNormal(a, b, c);
   assert(_finite(pl.normal.x));
   assert(_finite(pl.normal.y));
   assert(_finite(pl.normal.z));
   NormalizePlaneNormal(pl.normal);
   assert(fabs(pl.normal.x) <= 1.001f);
   assert(fabs(pl.normal.y) <= 1.001f);
   assert(fabs(pl.normal.z) <= 1.001f);
   d = -pl.normal.Dot(a);
   assert(_finite(d));
   (S_vector&)n = pl.normal;
}

                              //perspective frustum corners: the near plane corners
                              // scaled by this
#define CORNER_SCALE          100.0f

                              //the asserts (ours, also in SetFrustumPlane) give the function LS3DF's inline
                              // budget (docs/codegen.md, "Inlining"; 11 to 15 of the _finite ones match)
// LS3DF 0x1000ba30
void I3D_camera::UpdateV(){
   assert(fov > 0.0f);
   assert(aspect_ratio > 0.0f);
   assert(_finite(fov));
   assert(_finite(aspect_ratio));
   assert(_finite(range_n));
   assert(_finite(range_f));
   assert(_finite(near_range_n));
   assert(_finite(near_range_f));
   assert(_finite(ortho_scale));
   assert(_finite(near_half_x));
   assert(_finite(near_half_y));
   assert(_finite(near_proj_half_x));
   assert(_finite(near_proj_half_y));
   assert(_finite(matrix.m[2][0]) && _finite(matrix.m[2][1]) && _finite(matrix.m[2][2]));
   assert(_finite(matrix.m[3][0]) && _finite(matrix.m[3][1]) && _finite(matrix.m[3][2]));
   UpdateSector();
                              //view matrix: inverse of the world matrix (transposed rotation)
   view_matrix.Identity();
   view_matrix.m[0][0] = matrix.m[0][0];
   view_matrix.m[0][1] = matrix.m[1][0];
   view_matrix.m[0][2] = matrix.m[2][0];
   view_matrix.m[1][0] = matrix.m[0][1];
   view_matrix.m[1][1] = matrix.m[1][1];
   view_matrix.m[1][2] = matrix.m[2][1];
   view_matrix.m[2][0] = matrix.m[0][2];
   view_matrix.m[2][1] = matrix.m[1][2];
   view_matrix.m[2][2] = matrix.m[2][2];
   const S_vector &pos = matrix(3);
                              //corners of the view volume in world space (name from Insanity3D;
                              // a camera member in LS3D)
   S_vector frustum_pts[4];
   view_matrix(3) = S_vector(-pos.x, -pos.y, -pos.z) * view_matrix;
   inv_view_matrix.Inverse(view_matrix);
   view_proj.Make4X4(view_matrix, m_proj);
                              //backdrop: no translation
   view_matrix_backdrop = view_matrix;
   view_matrix_backdrop.m[3][0] = 0.0f;
   view_matrix_backdrop.m[3][1] = 0.0f;
   view_matrix_backdrop.m[3][2] = 0.0f;
   view_proj_backdrop.Make4X4(view_matrix_backdrop, m_proj_backdrop);
   inv_view_matrix_backdrop = inv_view_matrix;
   inv_view_matrix_backdrop.m[3][0] = 0.0f;
   inv_view_matrix_backdrop.m[3][1] = 0.0f;
   inv_view_matrix_backdrop.m[3][2] = 0.0f;
   view_proj_near.Make4X4(view_matrix, m_proj_near);
                              //view plane
   const S_vector &z_axis = matrix(2);
   (S_vector&)frustum[I3D_FRUSTUM_NORMAL].normals[0] = z_axis;
   frustum[I3D_FRUSTUM_NORMAL].d[0] = -z_axis.Dot(pos);
   if(orthogonal){
      assert(ortho_scale > 0.0f);
      assert(aspect_ratio > 0.0f);
                              //corners of the view box on the camera plane (z = 0) and
                              // two far corners (z = 1); a temp vector per corner (LS3DF shares
                              // their stack slots with other locals; not a loop: VC6 doesn't unroll
                              // it, LS3DF has 4 calls)
      float size_x = 1.0f / ortho_scale;
      float size_y = size_x / aspect_ratio;
                              //a double here: VC6 then stores and reloads -size_x for the first corner
                              // (one counted use more; the reload is merged into fst later), which gives
                              // LS3DF's stack slots of -size_x, &d[0], -size_y (guess, todo)
      double neg_x = -size_x;
      {
         S_vector v((float)neg_x, size_y, 0.0f);
         frustum_pts[0] = v * matrix;
      }
      {
         S_vector v(-size_x, -size_y, 0.0f);
         frustum_pts[1] = v * matrix;
      }
      {
         S_vector v(size_x, size_y, 0.0f);
         frustum_pts[2] = v * matrix;
      }
      {
         S_vector v(size_x, -size_y, 0.0f);
         frustum_pts[3] = v * matrix;
      }
      S_vector far_0 = S_vector(-size_x, -size_y, 1.0f) * matrix;
      S_vector far_2 = S_vector(size_x, size_y, 1.0f) * matrix;
                              //side planes
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL].normals[1], frustum[I3D_FRUSTUM_NORMAL].d[1],
         far_0, frustum_pts[0], frustum_pts[1]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL].normals[2], frustum[I3D_FRUSTUM_NORMAL].d[2],
         far_2, frustum_pts[3], frustum_pts[2]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL].normals[3], frustum[I3D_FRUSTUM_NORMAL].d[3],
         far_2, frustum_pts[2], frustum_pts[0]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL].normals[4], frustum[I3D_FRUSTUM_NORMAL].d[4],
         far_0, frustum_pts[1], frustum_pts[3]);
                              //backdrop: the view plane goes through the camera
      (S_vector&)frustum[I3D_FRUSTUM_BACKDROP].normals[0] = z_axis;
      frustum[I3D_FRUSTUM_BACKDROP].d[0] = 0.0f;
      SetFrustumPlane(frustum[I3D_FRUSTUM_BACKDROP].normals[1], frustum[I3D_FRUSTUM_BACKDROP].d[1],
         far_0, frustum_pts[0], frustum_pts[1]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_BACKDROP].normals[2], frustum[I3D_FRUSTUM_BACKDROP].d[2],
         far_2, frustum_pts[3], frustum_pts[2]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_BACKDROP].normals[3], frustum[I3D_FRUSTUM_BACKDROP].d[3],
         far_2, frustum_pts[2], frustum_pts[0]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_BACKDROP].normals[4], frustum[I3D_FRUSTUM_BACKDROP].d[4],
         far_0, frustum_pts[1], frustum_pts[3]);
                              //near: same as the normal frustum
      memcpy(frustum[I3D_FRUSTUM_NEAR].normals, frustum[I3D_FRUSTUM_NORMAL].normals,
         sizeof(frustum[I3D_FRUSTUM_NORMAL].normals));
      memcpy(frustum[I3D_FRUSTUM_NEAR].d, frustum[I3D_FRUSTUM_NORMAL].d, sizeof(frustum[I3D_FRUSTUM_NORMAL].d));
   }else{
      assert(range_n > 0.0f);
      assert(range_f > range_n);
      assert(near_range_n > 0.0f);
      assert(near_range_f > near_range_n);
      assert(near_half_x > 0.0f);
      assert(near_half_y > 0.0f);
                              //corners of the view pyramid: the near plane corners, scaled
                              // (constructor form: LS3DF's scheduling of the copies)
      {
         S_vector v(near_half_x * -CORNER_SCALE, near_half_y * CORNER_SCALE, range_n * CORNER_SCALE);
         frustum_pts[0] = v * matrix;
      }
      {
         S_vector v(near_half_x * -CORNER_SCALE, near_half_y * -CORNER_SCALE, range_n * CORNER_SCALE);
         frustum_pts[1] = v * matrix;
      }
      {
         S_vector v(near_half_x * CORNER_SCALE, near_half_y * CORNER_SCALE, range_n * CORNER_SCALE);
         frustum_pts[2] = v * matrix;
      }
      {
         S_vector v(near_half_x * CORNER_SCALE, near_half_y * -CORNER_SCALE, range_n * CORNER_SCALE);
         frustum_pts[3] = v * matrix;
      }
                              //side planes through the camera position
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL].normals[1], frustum[I3D_FRUSTUM_NORMAL].d[1],
         pos, frustum_pts[0], frustum_pts[1]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL].normals[2], frustum[I3D_FRUSTUM_NORMAL].d[2],
         pos, frustum_pts[3], frustum_pts[2]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL].normals[3], frustum[I3D_FRUSTUM_NORMAL].d[3],
         pos, frustum_pts[2], frustum_pts[0]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL].normals[4], frustum[I3D_FRUSTUM_NORMAL].d[4],
         pos, frustum_pts[1], frustum_pts[3]);
                              //backdrop: the view plane goes through the camera
      (S_vector&)frustum[I3D_FRUSTUM_BACKDROP].normals[0] = z_axis;
      frustum[I3D_FRUSTUM_BACKDROP].d[0] = 0.0f;
      SetFrustumPlane(frustum[I3D_FRUSTUM_BACKDROP].normals[1], frustum[I3D_FRUSTUM_BACKDROP].d[1],
         pos, frustum_pts[0], frustum_pts[1]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_BACKDROP].normals[2], frustum[I3D_FRUSTUM_BACKDROP].d[2],
         pos, frustum_pts[3], frustum_pts[2]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_BACKDROP].normals[3], frustum[I3D_FRUSTUM_BACKDROP].d[3],
         pos, frustum_pts[2], frustum_pts[0]);
      SetFrustumPlane(frustum[I3D_FRUSTUM_BACKDROP].normals[4], frustum[I3D_FRUSTUM_BACKDROP].d[4],
         pos, frustum_pts[1], frustum_pts[3]);
                              //near: the view plane of the normal frustum, the sides of
                              // the near projection (written out here, not SetFrustumPlane:
                              // LS3D and LS3DF inline GetNormal only in these 4 planes)
      frustum[I3D_FRUSTUM_NEAR].normals[0] = frustum[I3D_FRUSTUM_NORMAL].normals[0];
      frustum[I3D_FRUSTUM_NEAR].d[0] = frustum[I3D_FRUSTUM_NORMAL].d[0];
      S_vector near_corner_0 = S_vector(near_proj_half_x * -CORNER_SCALE, near_proj_half_y * CORNER_SCALE,
         near_range_n * CORNER_SCALE) * matrix;
      S_vector near_corner_1 = S_vector(near_proj_half_x * -CORNER_SCALE, near_proj_half_y * -CORNER_SCALE,
         near_range_n * CORNER_SCALE) * matrix;
      S_vector near_corner_2 = S_vector(near_proj_half_x * CORNER_SCALE, near_proj_half_y * CORNER_SCALE,
         near_range_n * CORNER_SCALE) * matrix;
      S_vector near_corner_3 = S_vector(near_proj_half_x * CORNER_SCALE, near_proj_half_y * -CORNER_SCALE,
         near_range_n * CORNER_SCALE) * matrix;
      {
         S_plane pl;
         pl.normal.GetNormal(pos, near_corner_0, near_corner_1);
         SetPlane(frustum[I3D_FRUSTUM_NEAR].normals[1], frustum[I3D_FRUSTUM_NEAR].d[1], pl.normal, pos);
      }
      {
         S_plane pl;
         pl.normal.GetNormal(pos, near_corner_3, near_corner_2);
         NormalizePlaneNormal(pl.normal);
         pl.d = -pl.normal.Dot(pos);
         (S_vector&)frustum[I3D_FRUSTUM_NEAR].normals[2] = pl.normal;
         frustum[I3D_FRUSTUM_NEAR].d[2] = pl.d;
      }
      {
         S_plane pl;
         pl.normal.GetNormal(pos, near_corner_2, near_corner_0);
         NormalizePlaneNormal(pl.normal);
         pl.d = -pl.normal.Dot(pos);
         (S_vector&)frustum[I3D_FRUSTUM_NEAR].normals[3] = pl.normal;
         frustum[I3D_FRUSTUM_NEAR].d[3] = pl.d;
      }
      {
         S_plane pl;
         pl.normal.GetNormal(pos, near_corner_1, near_corner_3);
         NormalizePlaneNormal(pl.normal);
         pl.d = -pl.normal.Dot(pos);
         (S_vector&)frustum[I3D_FRUSTUM_NEAR].normals[4] = pl.normal;
         frustum[I3D_FRUSTUM_NEAR].d[4] = pl.d;
      }
   }
}