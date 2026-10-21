#include "I3D\I3d_projector.h"
#include "I3D\I3d_driver.h"
#include <math.h>

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //LoadImage state (LS3D names; defined with the image code)
extern int LoadImageHandle;
extern LS3D_RESULT ImageErrFlg;
extern const char *ImageFileName;
extern int LoadMaterialu;     //number of loaded materials
extern I3D_material *LoadMaterialy[];  //loaded materials; material IDs start at 1

                              //LS3DF 0x101b45fc; its dynamic initializer (0x10048040) comes after
                              // ProcessRecList in LS3DF, so the original defines it there (name is a guess)
static S_vector projector_zero_vector(0.0f, 0.0f, 0.0f);

//----------------------------

// LS3DF 0x10045e30
I3D_projector::I3D_projector(){
   unknown_1d4 = I3D_VISUAL_PROJECTOR;
   orthogonal = true;
   texture = NULL;
   bound_volume.bbox = I3D_bbox(S_vector(-1.0f, -1.0f, 0.0f), S_vector(1.0f, 1.0f, 1.0f));
   material = NULL;
   unknown_1e4 = 100.0f;
   alpha = 1.0f;
   reverse_factor = .5f;
   unknown_208 = NULL;
   unknown_20c = 0;
   unknown_210 = 0;
   unknown_214 = NULL;
   unknown_230 = 0;
   unknown_234 = 0;
   unknown_238 = 0;
   unknown_23c = NULL;
   projector_lock = (I3D_LOCK)0;
                              //sphere around the box
   bound_volume.bsphere.pos = S_vector(0.0f, 0.0f, .5f);
   bound_volume.bsphere.radius = (float)sqrt(1.0 + 1.0 + .5 * .5);
   unknown_240 = projector_zero_vector;
   color = UnitVector;
   mode = (PROJECTOR_MODE)0;
   unknown_24c = -1;
   unknown_250 = 0;
   unknown_254 = 0;
   unknown_258 = 0;
   unknown_25c = 0;
                              //both buffers in one memset (two Clear calls give other code)
   memset(&unknown_218, 0, sizeof(unknown_218) + sizeof(unknown_224));
}

//----------------------------

// LS3DF 0x10046240
void I3D_projector::SetTexture(ITexture *const tex){
   if(texture != tex){
      if(texture)
         texture->Release();
      texture = tex;
      if(tex)
         tex->AddRef();
   }
}

//----------------------------

// LS3DF 0x10046270
void I3D_projector::SetMaterial(I3D_material *const mat){
   if(material != mat){
      if(material)
         material->Release();
      material = mat;
      if(mat)
         ++mat->ref;
   }
}

//----------------------------

// LS3DF 0x100462a0
void I3D_projector::SetOrthogonal(bool on){
   orthogonal = on;
   unknown_25c = 0;
   unknown_254 = 0;
}

//----------------------------

// LS3DF 0x100462c0
void I3D_projector::SetColor(const S_vector &c){
   color = c;
   if(color.x < 0.0f)
      color.x = 0.0f;
   else
   if(color.x > 1.0f)
      color.x = 1.0f;
   if(color.y < 0.0f)
      color.y = 0.0f;
   else
   if(color.y > 1.0f)
      color.y = 1.0f;
   if(color.z < 0.0f)
      color.z = 0.0f;
   else
   if(color.z > 1.0f)
      color.z = 1.0f;
   unknown_25c = 0;
   unknown_254 = 0;
}

//----------------------------

// LS3DF 0x100463a0
void I3D_projector::SetAlpha(float a){
   alpha = a;
   if(a < 0.0f)
      alpha = 0.0f;
   unknown_25c = 0;
   unknown_254 = 0;
}

//----------------------------

// LS3DF 0x100463f0
void I3D_projector::SetReverseFactor(float factor){
   reverse_factor = factor;
   if(factor < 0.0f)
      reverse_factor = 0.0f;
   else
   if(factor > 1.0f)
      reverse_factor = 1.0f;
   unknown_25c = 0;
   unknown_254 = 0;
}

//----------------------------

// LS3DF 0x10046460
void I3D_projector::SetMode(PROJECTOR_MODE m){
   mode = m;
   unknown_25c = 0;
   unknown_254 = 0;
}

//----------------------------

// LS3DF 0x10046480
void I3D_projector::SetProjectorLock(I3D_LOCK lock){
   projector_lock = lock;
   unknown_25c = 0;
   unknown_254 = 0;
}

//----------------------------

// LS3DF 0x100464a0
void I3D_projector::UpdateV(){
   if(!(vis_flags & VISF_0040) && (frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2))){
      vis_flags &= ~VISF_1C0000;
      unknown_258 = 0;
   }
}

//----------------------------

// LS3DF 0x10048960
void I3D_projector::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, &orthogonal, 1);
   dtaRead(LoadImageHandle, &mode, 1);
   int mat_id = 0;
   dtaRead(LoadImageHandle, &mat_id, 2);
   if(mat_id > LoadMaterialu){
      dbgPrintf("!! Invalid material ID:%d  materialu:%d  I3D_projector::LoadImage() %s",
         mat_id, LoadMaterialu, ImageFileName);
      ImageErrFlg = I3DERR_FILECORRUPTED;
      return;
   }
   material = LoadMaterialy[mat_id - 1];
   ++material->ref;
}

//----------------------------
