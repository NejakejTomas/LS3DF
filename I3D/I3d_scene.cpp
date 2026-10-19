#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_driver.h"

//----------------------------

// LS3DF 0x10049120
I3D_SCENE_CALLBACK_PROC *I3D_scene::SetCallback(I3D_SCENE_CALLBACK_PROC *const cb, unsigned int user){
   if(!cb)
      scn_callback_user = 0;
   else
      scn_callback_user = user;
   I3D_SCENE_CALLBACK_PROC *old_cb = scn_callback;
   scn_callback = cb;
   return old_cb;
}

//----------------------------

// LS3DF 0x10049160
LS3D_RESULT I3D_scene::Render(){
   return pI3DDriver->Render(this);
}

//----------------------------

// LS3DF 0x10049520
void I3D_scene::SetGlobalColor(const S_vector &color){
   I3D_sector *sct = primary_sector;
   int i = sct->lights.size();
   I3D_light **lights = &sct->lights[0];
   while(i--)
      lights[i]->SetColor(color);
}

//----------------------------

// LS3DF 0x1004a050
LS3D_RESULT I3D_scene::DeleteTickFrame(I3D_frame *const frm){
   if(tick_frames.fast_pop(frm)){
      frm->frm_flags &= ~FRMF_TICK;
      return I3D_OK;
   }
   return I3DERR_OBJECTNOTFOUND;
}

//----------------------------

// LS3DF 0x1004a1d0
I3D_sector *I3D_scene::GetSector(const S_vector &pos, I3D_sector *suggest_sector) const{
   if(suggest_sector && !(suggest_sector->sct_flags&SCTF_NO_SUGGEST)){
      if(suggest_sector->CheckPoint(pos))
         return suggest_sector;
   }
   I3D_sector *sct = first_sector;
   for(int i = num_sectors; i--; sct = sct->next_sector){
      if(sct->CheckPoint(pos))
         return sct;
   }
   return primary_sector;
}

//----------------------------

// LS3DF 0x1004a240
I3D_sector *I3D_scene::GetSector(const S_vector &pos, I3D_sector **sectors, int num_sectors) const{
   for(int i = num_sectors; i--; ){
      if(sectors[i]->CheckPoint(pos))
         return sectors[i];
   }
   return primary_sector;
}

//----------------------------

// LS3DF 0x1004a280
LS3D_RESULT I3D_scene::SetFrameSectorPos(I3D_frame *frm, const S_vector &pos){
                              //find the sector the frame is in
   I3D_frame *prnt;
   for(prnt = frm->parent; prnt; prnt = prnt->parent){
      if(prnt->type == FRAME_SECTOR){
         unsigned int sct_flags = ((I3D_sector*)prnt)->sct_flags;
         if(sct_flags&SCTF_KEEP_FRAMES)
            return I3D_OK;
         if(sct_flags&SCTF_KEEP_FRAMES_2)
            return I3D_OK;
         break;
      }
   }
   I3D_sector *sct = GetSector(pos, NULL);
   if(prnt == sct)
      return I3D_OK;
   return frm->LinkTo(sct, 1);
}

//----------------------------

// LS3DF 0x1004a840
void I3D_scene::SetBackdropRange(float range_n, float range_f){
   backdrop_range_n = range_n;
   backdrop_range_f = range_f;
}

//----------------------------

// LS3DF 0x1004a9c0
LS3D_RESULT I3D_scene::SetViewport(unsigned int l, unsigned int t, unsigned int r, unsigned int b){
   viewport_l = l;
   viewport_t = t;
   viewport_r = r;
   viewport_b = b;
   viewport_size_half[0] = (r - l) * .5f;
   viewport_size_half[1] = (int)(t - b) * .5f;
   viewport_center[0] = (int)l + viewport_size_half[0];
   viewport_center[1] = (int)t - viewport_size_half[1];
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1004aa50
void I3D_scene::SetViewProjMatrix(const S_matrix &m){
   m_view_proj = m;
   for(int i = 0; i < 4; i++){
      m_view_proj.m[i][0] = viewport_size_half[0] * m.m[i][0];
      m_view_proj.m[i][1] = m.m[i][1] * viewport_size_half[1];
   }
}

//----------------------------
