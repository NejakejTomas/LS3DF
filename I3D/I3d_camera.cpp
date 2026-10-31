#include "I3D\I3d_camera.h"
#include "I3D\I3d_scene.h"
#include "IGraph\IGraph.h"
#include <math.h>
#include <string.h>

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
   unknown_224.Identity();
   view_proj_backdrop = m_proj_backdrop;
   view_matrix_backdrop.Identity();
   unknown_2a4.Identity();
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
      unknown_224.Identity();
      m_proj = cam->m_proj;
      view_proj = cam->m_proj;
      view_matrix_backdrop.Identity();
      unknown_2a4.Identity();
      m_proj_backdrop = cam->m_proj_backdrop;
      view_proj_backdrop = cam->m_proj_backdrop;
      m_proj_near = cam->m_proj_near;
   }
   return I3D_OK;
}

//----------------------------

                              //not 100%: LS3DF sets up the registers of the m_proj_backdrop copy before
                              // the orthogonal test (we: in each branch); we pop esi/edi before the last
                              // fchs of the orthogonal part (LS3DF: after). Elements are written with
                              // S_matrix::operator() (m[0][0] and m_proj_backdrop directly): it keeps
                              // the store order of LS3DF
// LS3DF 0x1000b400
void I3D_camera::UpdateCameraMatrices(){
   memset(&m_proj, 0, sizeof(m_proj));
   if(orthogonal){
      m_proj.m[0][0] = ortho_scale;
      float scale_z = 1.0f / (range_f - range_n);
      m_proj(1, 1) = aspect_ratio * ortho_scale;
      m_proj(2, 2) = scale_z;
      m_proj(3, 2) = -(scale_z * range_n);
      m_proj(3, 3) = 1.0f;
      m_proj_backdrop = m_proj;
      if(scene){
         scale_z = 1.0f / (scene->backdrop_range_f - scene->backdrop_range_n);
         m_proj_backdrop.m[2][2] = scale_z;
         m_proj_backdrop.m[3][2] = -(scale_z * scene->backdrop_range_n);
      }else{
         scale_z = 1.0f / (range_f * 1000.0f - range_n * 10.0f);
         m_proj_backdrop.m[2][2] = scale_z;
         m_proj_backdrop.m[3][2] = scale_z * range_n * -10.0f;
      }
      m_proj_near = m_proj;
                              //LS3DF uses the backdrop scale here
      m_proj_near(3, 2) = -(scale_z * near_range_n);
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
   m_proj(3, 2) = -(scale_z * range_n);
   near_half_x = range_n / ctg;
   near_half_y = range_n / ctg_y;
   m_proj_backdrop = m_proj;
   if(scene){
      scale_z = scene->backdrop_range_f / (scene->backdrop_range_f - scene->backdrop_range_n);
      m_proj_backdrop.m[2][2] = scale_z;
      m_proj_backdrop.m[3][2] = -(scale_z * scene->backdrop_range_n);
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
   m_proj_near(3, 2) = -(scale_z * near_range_n);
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
   if(scene)
      curr_sector = scene->GetSector((const S_vector&)GetMatrix().m[3], curr_sector);
   else{
      curr_sector = NULL;
                              //LS3DF updates the world matrix here too
      GetMatrix();
   }
}

//----------------------------

                              //set plane i of fp to the plane of the triangle a, b, c (normalized)
inline void SetFrustumPlane(S_frustum_planes &fp, int i, const S_vector &a, const S_vector &b,
   const S_vector &c){
   S_vector normal;
   normal.GetNormal(a, b, c);
   normal.Normalize();
   (S_vector&)fp.normals[i] = normal;
   fp.d[i] = -normal.Dot(a);
}

                              //perspective frustum corners: the near plane corners
                              // scaled by this
#define CORNER_SCALE          100.0f

                              //not 100%: inline budget: LS3DF calls GetNormal out of line
                              // in the normal and backdrop planes but inlines all Normalize
                              // and almost all Dot calls (about 9000 bytes; ours 2928); a
                              // macro instead of SetFrustumPlane did not help
// LS3DF 0x1000ba30
void I3D_camera::UpdateV(){
                              //same as UpdateSector() (inlined in LS3DF)
   if(scene)
      curr_sector = scene->GetSector((const S_vector&)GetMatrix().m[3], curr_sector);
   else{
      curr_sector = NULL;
      GetMatrix();
   }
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
   const S_vector &pos = (const S_vector&)matrix.m[3];
   (S_vector&)view_matrix.m[3] = S_vector(-pos.x, -pos.y, -pos.z) * view_matrix;
   unknown_224.Inverse(view_matrix);
   view_proj.Make4X4(view_matrix, m_proj);
                              //backdrop: no translation
   view_matrix_backdrop = view_matrix;
   view_matrix_backdrop.m[3][0] = 0.0f;
   view_matrix_backdrop.m[3][1] = 0.0f;
   view_matrix_backdrop.m[3][2] = 0.0f;
   view_proj_backdrop.Make4X4(view_matrix_backdrop, m_proj_backdrop);
   unknown_2a4 = unknown_224;
   unknown_2a4.m[3][0] = 0.0f;
   unknown_2a4.m[3][1] = 0.0f;
   unknown_2a4.m[3][2] = 0.0f;
   view_proj_near.Make4X4(view_matrix, m_proj_near);
                              //view plane
   const S_vector &z_axis = (const S_vector&)matrix.m[2];
   (S_vector&)frustum[I3D_FRUSTUM_NORMAL].normals[0] = z_axis;
   frustum[I3D_FRUSTUM_NORMAL].d[0] = -z_axis.Dot(pos);

   if(orthogonal){
                              //corners of the view box on the camera plane (z = 0) and
                              // two far corners (z = 1)
      float size_x = 1.0f / ortho_scale;
      float size_y = size_x / aspect_ratio;
      S_vector corner_0 = S_vector(-size_x, size_y, 0.0f) * matrix;
      S_vector corner_1 = S_vector(-size_x, -size_y, 0.0f) * matrix;
      S_vector corner_2;
      corner_2 = (S_vector(size_x, size_y, 0.0f) * matrix);
      S_vector corner_3 = S_vector(size_x, -size_y, 0.0f) * matrix;
      S_vector far_0 = S_vector(-size_x, -size_y, 1.0f) * matrix;
      S_vector far_2 = S_vector(size_x, size_y, 1.0f) * matrix;
                              //side planes
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL], 1, far_0, corner_0, corner_1);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL], 2, far_2, corner_3, corner_2);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL], 3, far_2, corner_2, corner_0);
      SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL], 4, far_0, corner_1, corner_3);
                              //backdrop: the view plane goes through the camera
      S_frustum_planes &fp_back = frustum[I3D_FRUSTUM_BACKDROP];
      (S_vector&)fp_back.normals[0] = z_axis;
      fp_back.d[0] = 0.0f;
      SetFrustumPlane(fp_back, 1, far_0, corner_0, corner_1);
      SetFrustumPlane(fp_back, 2, far_2, corner_3, corner_2);
      SetFrustumPlane(fp_back, 3, far_2, corner_2, corner_0);
      SetFrustumPlane(fp_back, 4, far_0, corner_1, corner_3);
                              //near: same as the normal frustum
      memcpy(frustum[I3D_FRUSTUM_NEAR].normals, frustum[I3D_FRUSTUM_NORMAL].normals,
         sizeof(frustum[I3D_FRUSTUM_NORMAL].normals));
      memcpy(frustum[I3D_FRUSTUM_NEAR].d, frustum[I3D_FRUSTUM_NORMAL].d, sizeof(frustum[I3D_FRUSTUM_NORMAL].d));
      return;
   }
                              //corners of the view pyramid: the near plane corners, scaled
   S_vector corner_0;
   corner_0 = S_vector(near_half_x * -CORNER_SCALE, near_half_y * CORNER_SCALE,
      range_n * CORNER_SCALE) * matrix;
   S_vector corner_1 = S_vector(near_half_x * -CORNER_SCALE, near_half_y * -CORNER_SCALE,
      range_n * CORNER_SCALE) * matrix;
   S_vector corner_2 = S_vector(near_half_x * CORNER_SCALE, near_half_y * CORNER_SCALE,
      range_n * CORNER_SCALE) * matrix;
   S_vector corner_3 = S_vector(near_half_x * CORNER_SCALE, near_half_y * -CORNER_SCALE,
      (range_n * CORNER_SCALE)) * matrix;
                              //side planes through the camera position
   SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL], 1, pos, corner_0, corner_1);
   SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL], 2, pos, corner_3, corner_2);
   SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL], 3, pos, corner_2, corner_0);
   SetFrustumPlane(frustum[I3D_FRUSTUM_NORMAL], 4, pos, corner_1, corner_3);
                              //backdrop: the view plane goes through the camera
   S_frustum_planes &fp_back = frustum[I3D_FRUSTUM_BACKDROP];
   (S_vector&)fp_back.normals[0] = z_axis;
   fp_back.d[0] = 0.0f;
   SetFrustumPlane(fp_back, 1, pos, corner_0, corner_1);
   SetFrustumPlane(fp_back, 2, pos, corner_3, corner_2);
   SetFrustumPlane(fp_back, 3, pos, corner_2, corner_0);
   SetFrustumPlane(fp_back, 4, pos, corner_1, corner_3);
                              //near: the view plane of the normal frustum, the sides of
                              // the near projection
   S_frustum_planes &fp_near = frustum[I3D_FRUSTUM_NEAR];
   fp_near.normals[0] = frustum[I3D_FRUSTUM_NORMAL].normals[0];
   fp_near.d[0] = frustum[I3D_FRUSTUM_NORMAL].d[0];
   S_vector near_corner_0 = S_vector(near_proj_half_x * -CORNER_SCALE,
      near_proj_half_y * CORNER_SCALE, near_range_n * CORNER_SCALE) * matrix;
   S_vector near_corner_1 = S_vector(near_proj_half_x * -CORNER_SCALE,
      near_proj_half_y * -CORNER_SCALE, near_range_n * CORNER_SCALE) * matrix;
   S_vector near_corner_2 = S_vector(near_proj_half_x * CORNER_SCALE,
      near_proj_half_y * CORNER_SCALE, near_range_n * CORNER_SCALE) * matrix;
   S_vector near_corner_3 = S_vector(near_proj_half_x * CORNER_SCALE,
      near_proj_half_y * -CORNER_SCALE, near_range_n * CORNER_SCALE) * matrix;
   SetFrustumPlane(fp_near, 1, pos, near_corner_0, near_corner_1);
   SetFrustumPlane(fp_near, 2, pos, near_corner_3, near_corner_2);
   SetFrustumPlane(fp_near, 3, pos, near_corner_2, near_corner_0);
   SetFrustumPlane(fp_near, 4, pos, near_corner_1, near_corner_3);
}