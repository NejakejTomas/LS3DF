#include "I3D\I3d_visual.h"
#include "I3D\I3d_driver.h"

//----------------------------

// LS3DF 0x1005a200
I3D_visual::I3D_visual(){
   type = FRAME_VISUAL;
   inv_geo_matrix.Identity();
   bound_volume.bbox.Invalidate();
   bound_volume.bsphere.pos = S_vector(0.0f, 0.0f, 0.0f);
   bound_volume.bsphere.radius = 0.0f;
   bound_volume_w.bbox.Invalidate();
   bound_volume_w.bsphere.pos = S_vector(0.0f, 0.0f, 0.0f);
   bound_volume_w.bsphere.radius = 0.0f;
   vis_flags = 0x2200;        //meaning of the flags not known
}

//----------------------------

// LS3DF 0x1005a370
I3D_visual::~I3D_visual(){
}

//----------------------------

// LS3DF 0x1005a390
void I3D_visual::UpdateV(){
   if(!(vis_flags & VISF_0040) && (frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2)))
      vis_flags &= ~VISF_1C0000;
}

//----------------------------

// LS3DF 0x1005a3c0
void I3D_visual::SetSpace(bool on){
   if(vis_flags & VISF_0040){
      if(on)
         return;
   }else{
      if(!on)
         return;
   }
   dbgPrintf("!! Unsupported for visual type:%s  I3D_visual::SetSpace()\tthis:0x%x  %s",
      pI3DDriver->VisualType2String((I3D_VISUAL_TYPE)visual_type), this, GetName());
}

//----------------------------

// LS3DF 0x1005a410
void I3D_visual::SetShadowMode(SHADOW_MODE mode){
   switch(mode){
   case SHADOW_MODE_0:
      vis_flags &= ~(VISF_SHADOW_1 | VISF_SHADOW_2);
      break;
   case SHADOW_MODE_1:
      vis_flags = (vis_flags & ~VISF_SHADOW_2) | VISF_SHADOW_1;
      break;
   case SHADOW_MODE_2:
      vis_flags |= VISF_SHADOW_1 | VISF_SHADOW_2;
      break;
   }
}

//----------------------------

// LS3DF 0x1005a460
SHADOW_MODE I3D_visual::GetShadowMode() const{
   if(vis_flags & VISF_SHADOW_2)
      return SHADOW_MODE_2;
   return (vis_flags & VISF_SHADOW_1) ? SHADOW_MODE_1 : SHADOW_MODE_0;
}

//----------------------------

// LS3DF 0x1005a480
void I3D_visual::SetProjectorMode(SHADOW_MODE mode){
   switch(mode){
   case SHADOW_MODE_0:
      vis_flags &= ~(VISF_PROJECTOR_1 | VISF_PROJECTOR_2);
      break;
   case SHADOW_MODE_1:
      vis_flags = (vis_flags & ~VISF_PROJECTOR_2) | VISF_PROJECTOR_1;
      break;
   case SHADOW_MODE_2:
      vis_flags |= VISF_PROJECTOR_1 | VISF_PROJECTOR_2;
      break;
   }
}

//----------------------------

// LS3DF 0x1005a4d0
SHADOW_MODE I3D_visual::GetProjectorMode() const{
   if(vis_flags & VISF_PROJECTOR_2)
      return SHADOW_MODE_2;
   return (vis_flags & VISF_PROJECTOR_1) ? SHADOW_MODE_1 : SHADOW_MODE_0;
}

//----------------------------

// LS3DF 0x1005a4f0
void I3D_visual::UpdateBoundProc(){
   vis_flags |= VISF_20000;
}

//----------------------------

// LS3DF 0x1005a510
void I3D_visual::UpdateWBoundProc(){
   vis_flags |= VISF_40000;
   bound_volume_w.bbox.Invalidate();
   if(!(vis_flags & VISF_20000))
      UpdateBoundProc();
   if(bound_volume.bbox.IsValid()){
      const S_vector *verts = BBoxVertices(bound_volume.bbox);
      bound_volume_w.bbox.min = bound_volume_w.bbox.max = *verts * GetMatrix();
      for(int i = 7; i--; ){
         ++verts;
         AbsorbVertex(bound_volume_w.bbox, *verts * GetMatrix());
      }
      S_vector half_size = (bound_volume_w.bbox.max - bound_volume_w.bbox.min) * .5f;
      bound_volume_w.bsphere.pos = bound_volume_w.bbox.min + half_size;
      bound_volume_w.bsphere.radius = (float)sqrt(half_size.Square());
   }else{
      bound_volume_w.bsphere.pos.x = 0.0f;
      bound_volume_w.bsphere.pos.y = 0.0f;
      bound_volume_w.bsphere.pos.z = 0.0f;
      bound_volume_w.bsphere.radius = 0.0f;
   }
}

//----------------------------

// LS3DF 0x1005a730
void I3D_visual::SetBoundVolume(const I3D_bvolume &bvol){
   bound_volume = bvol;
   if(!(vis_flags & VISF_0040))
      vis_flags &= ~VISF_40000;
}

//----------------------------
                              //not inline: LS3DF folds NumLevels with strmbase's plain functions (a plain function
                              // and an inline copy never fold) and has SetWeight, GetWeight at the end of this object
// LS3DF 0x10087520
int I3D_void_interface::NumLevels() const{
   return 0;
}

//----------------------------

// LS3DF 0x10087520
int I3D_void_interface::NumRegions() const{
   return 0;
}

//----------------------------

// LS3DF 0x1005a760
LS3D_RESULT I3D_void_interface::SetWeight(int, int, float){
   return I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x1005a770
float I3D_void_interface::GetWeight(int, int) const{
   return 0.0f;
}

//----------------------------
