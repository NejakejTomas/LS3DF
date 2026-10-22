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

                              //not 100%: the start (register setup before the orthogonal test) and the
                              // perspective part differ: LS3DF keeps ctg * aspect_ratio on the FPU stack
                              // for near_half_y, we compute it again. Elements are written with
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
   m_proj.m[0][0] = ctg;
   m_proj(1, 1) = ctg * aspect_ratio;
   float scale_z = range_f / (range_f - range_n);
   m_proj(2, 2) = scale_z;
   m_proj(2, 3) = 1.0f;
   m_proj(3, 2) = -(scale_z * range_n);
   near_half_x = range_n / ctg;
   near_half_y = range_n / (ctg * aspect_ratio);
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
   m_proj_near.m[0][0] = ctg;
   m_proj_near(1, 1) = ctg * aspect_ratio;
   scale_z = near_range_f / (near_range_f - near_range_n);
   m_proj_near(2, 2) = scale_z;
   m_proj_near(2, 3) = 1.0f;
   m_proj_near(3, 2) = -(scale_z * near_range_n);
   ++change_count;
   near_proj_half_x = near_range_n / ctg;
   near_proj_half_y = near_range_n / (ctg * aspect_ratio);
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