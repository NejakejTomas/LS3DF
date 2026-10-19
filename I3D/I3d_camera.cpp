#include "I3D\I3d_camera.h"
#include "I3D\I3d_scene.h"

//----------------------------

// LS3DF 0x1000b290
LS3D_RESULT I3D_camera::Duplicate(I3D_frame *const src){
   LS3D_RESULT ir = I3D_frame::Duplicate(src);
   if(I3D_FAIL(ir))
      return ir;
   const I3D_camera *cam = (const I3D_camera*)src;
   if(cam->type == FRAME_CAMERA){
      unknown_140 = cam->unknown_140;
      unknown_144 = cam->unknown_144;
      unknown_148 = cam->unknown_148;
      unknown_14c = cam->unknown_14c;
      unknown_150 = cam->unknown_150;
      unknown_154 = cam->unknown_154;
      unknown_158 = cam->unknown_158;
      scene = NULL;
      curr_sector = NULL;
      unknown_15c = cam->unknown_15c;
      unknown_160 = cam->unknown_160;
      unknown_3fc = 0;
      unknown_400 = 0;
      unknown_3e4 = cam->unknown_3e4;
      unknown_3e8 = cam->unknown_3e8;
      frm_flags |= FRMF_08000000;
      unknown_164.Identity();
      unknown_224.Identity();
      unknown_1a4 = cam->unknown_1a4;
      unknown_1e4 = cam->unknown_1a4;
      unknown_264.Identity();
      unknown_2a4.Identity();
      unknown_2e4 = cam->unknown_2e4;
      unknown_324 = cam->unknown_2e4;
      unknown_364 = cam->unknown_364;
   }
   return I3D_OK;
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