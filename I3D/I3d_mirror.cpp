#include "IGraph\IGraph_i.h"
#include "I3D\I3d_mirror.h"
#include "I3D\I3d_camera.h"

extern unsigned int RenderNumber;   //render.cpp
extern float FOVDistCorrection;  //LS3D name; set by the render code
extern unsigned int m_HardwareCaps;  //IGraph.cpp
extern int renderState[];        //I3d_driver.cpp (public in LS3D: ?renderState@@3PAHA)
                              //render state index (name from Insanity3D, value from LS3DF)
#define RS_DRAWMIRRORS        59

//----------------------------

// LS3DF 0x100319f0
void I3D_mirror::SetColor(const S_vector &c){
   color = c;
   if(color.x < 0.0f)
      color.x = 0.0f;
   else if(color.x > 1.0f)
      color.x = 1.0f;
   if(color.y < 0.0f)
      color.y = 0.0f;
   else if(color.y > 1.0f)
      color.y = 1.0f;
   if(color.z < 0.0f)
      color.z = 0.0f;
   else if(color.z > 1.0f)
      color.z = 1.0f;
}

//----------------------------

// LS3DF 0x100321b0
void I3D_mirror::TestVisibility(){
                              //unknown_13c: last frame in which the mirror was rendered (guess)
   if(unknown_13c != RenderNumber){
      mirror_flags &= ~MIRF_VISIBLE;
      return;
   }
   S_vector dir = (const S_vector&)GetMatrix().m[2];
   dir.Normalize();
                              //a copy: LS3DF rotates a second temporary
   S_vector cam_dir = S_vector(dir).RotateByMatrix(pCurrentCamera->unknown_164);
   if(cam_dir.z > 0.0f){
                              //facing away from the camera
      if(cam_dir.z / cam_dir.Magnitude() > cos(pCurrentCamera->unknown_140 * .5f)){
         mirror_flags &= ~(MIRF_VISIBLE | MIRF_DRAW);
         return;
      }
   }
   mirror_flags |= MIRF_VISIBLE;
   float dist = FOVDistCorrection * draw_dist;
   I3D_camera *cam = pCurrentCamera;
   S_vector cam_to_mirror = (const S_vector&)GetMatrix().m[3] - (const S_vector&)cam->GetMatrix().m[3];
                              //"!(a > b)": "a <= b" gives another compare
   if(!(cam_to_mirror.Square() > dist * dist) && (m_HardwareCaps & 1) && renderState[RS_DRAWMIRRORS])
      mirror_flags |= MIRF_DRAW;
   else
      mirror_flags &= ~MIRF_DRAW;
}

//----------------------------

                              //not 100%: in the first coordinate of the box center LS3DF loads max.x first,
                              // we load min.x first (4 bytes)
// LS3DF 0x100331b0
void I3D_mirror::SetViewBox(const I3D_bbox &bbox, const S_matrix &matrix){
   view_matrix = matrix;
                              //scale the axes by half the box size
   (*(S_vector*)view_matrix.m[0]) *= (bbox.max.x - bbox.min.x) * .5f;
   (*(S_vector*)view_matrix.m[1]) *= (bbox.max.y - bbox.min.y) * .5f;
   (*(S_vector*)view_matrix.m[2]) *= (bbox.max.z - bbox.min.z) * .5f;
                              //position: the box center in world space
   S_vector center = (bbox.max + bbox.min) * .5f;
                              //a reference: a direct store loads mirror_flags one move earlier
   S_vector &pos = *(S_vector*)view_matrix.m[3];
   pos = center * view_matrix;
   mirror_flags &= ~MIRF_0004;
   mirror_flags |= MIRF_0001;
}

//----------------------------
                              //set D3DRS_CLIPPING if the clip state changed; clipping is on for state 1
// LS3DF 0x100333d0
void setNewClipState(CLIP_STATE state){

   if(m_CurrClipState != state){
      m_CurrClipState = state;
      if(state == (CLIP_STATE)1)
         m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, TRUE);
      else
         m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, FALSE);
   }
}

//----------------------------
