#include "I3D\I3d_light.h"
#include "I3D\I3d_sector.h"

                              //rw_data.dll (LS3D: _dtaRead@12)
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //rw_data handle of the image being loaded (I3d_frame.cpp)
extern int LoadImageHandle;

//----------------------------

                              //not 100%: S_vector temporaries (color, scaled_color, world_pos) are not
                              // copied through the stack, EDI is saved only in one branch, fmul operand
                              // order of the scaled ranges differs (same logic)
// LS3DF 0x100201f0
I3D_light::I3D_light():
   light_sectors(32),
   color(S_vector(1.0f, 1.0f, 1.0f))
{
   type = FRAME_LIGHT;
   power = 1.0f;
   ltype = I3DLIGHT_DIRECTIONAL;
   range_f = 100.0f;
   range_n = 1.0f;
   SetDir(S_vector(1.0f, -1.0f, 1.0f), 0.0f);
   world_pos = S_vector(0.0f, 0.0f, 0.0f);
   S_vector dir;
   cone_in = PI * 20.0f / 180.0f;
   cone_out = 40.0f * PI / 180.0f;
   mode = 0xff6b;
                              //local z axis, normalized if f_matrix was already valid
                              //the triple '== 0' (= !(frm_flags & FRMF_0010)) gives code closer to LS3DF's
                              // (found by tools/fuzz.py)
   if((((frm_flags & FRMF_0010) == 0) == 0) == 0){
      frm_flags |= FRMF_0010;
      rot.Normalize();
      f_matrix.SetRot3(rot);
      dir = (const S_vector&)f_matrix.m[2];
   }else{
      dir = (const S_vector&)f_matrix.m[2];
      dir.Normalize();
   }
   world_dir = dir;

   range_n_scaled = range_n * unknown_114;
   scaled_color = S_vector(1.0f, 1.0f, 1.0f);
   float rf = unknown_114 * range_f;
   range_delta = rf - range_n_scaled;
   range_f_scaled = rf;
   range_f_scaled_2 = rf * rf;

   float co = (float)cos(cone_out * .5);
   cos_cone_out = co;
   float ci = (float)cos(cone_in * .5);
   cos_cone_in = ci;
   float d = ci - co;
   if(d > 0.0f)
      cone_k = 1.0f / d;
   else
      cone_k = 0.0f;

   change_count = rand();
   spot_radius = range_f / (2.0f * sin((PI - cone_out * .5f) * .5f));
   spot_radius_scaled = spot_radius * unknown_114;
   S_vector z = (const S_vector&)GetMatrix().m[2];
   z.Normalize();
   spot_pos = z * spot_radius_scaled + (const S_vector&)GetMatrix().m[3];
   Update();
}

//----------------------------

                              //not 100%: we store EH state 0 before the list is freed and keep a
                              // zero in a register; same logic
// LS3DF 0x10020760
I3D_light::~I3D_light(){
   int num = light_sectors.size();
   I3D_sector **sectors = light_sectors.begin();
   while(num--){
      (*sectors)->DeleteLight(this);
      sectors++;
   }
}

//----------------------------

// LS3DF 0x10020800
void I3D_light::SetLightType(I3D_LIGHTTYPE t){
   if(ltype == t)
      return;
   ++change_count;
   int i;
   if(!IsFogType(ltype)){
      ltype = t;
      if(!IsFogType(t)){
         for(i = light_sectors.size(); i--; )
            ++light_sectors[i]->sct_change_count;
      }else{
         for(i = light_sectors.size(); i--; )
            light_sectors[i]->AddLight(this);
      }
      UpdateSpotRadius();
   }else{
                              //move the light to the other light list of its sectors
      for(i = light_sectors.size(); i--; )
         light_sectors[i]->DeleteLight(this);
      ltype = t;
      for(i = light_sectors.size(); i--; )
         light_sectors[i]->AddLight(this);
   }
}

//----------------------------

// LS3DF 0x10020930
void I3D_light::SetColor(const S_vector &c){
   color = c;
   scaled_color = color * power;
   for(int i = light_sectors.size(); i--; )
      ++light_sectors[i]->sct_change_count;
   ++change_count;
}

//----------------------------

// LS3DF 0x100209e0
void I3D_light::SetColor(float r, float g, float b){
   color.x = r;
   color.y = g;
   color.z = b;
   scaled_color = color * power;
   for(int i = light_sectors.size(); i--; )
      ++light_sectors[i]->sct_change_count;
   ++change_count;
}

//----------------------------

// LS3DF 0x10020a90
void I3D_light::SetPower(float p){
   power = p;
   scaled_color = color * power;
   for(int i = light_sectors.size(); i--; )
      ++light_sectors[i]->sct_change_count;
   ++change_count;
}

//----------------------------

// LS3DF 0x10020b20
void I3D_light::SetRange(float r_near, float r_far){
   range_n = r_near;
   float rf = (r_far > r_near) ? r_far : r_near;
   range_f = rf;
   if(!IsFogType(ltype)){
      r_near *= unknown_114;
      range_n_scaled = r_near;
      rf *= unknown_114;
      range_f_scaled = rf;
      range_f_scaled_2 = rf * rf;
      range_delta = rf - r_near;
   }else{
      range_n_scaled = r_near * .01f;
      range_f_scaled = rf * .01f;
   }
   for(int i = light_sectors.size(); i--; )
      ++light_sectors[i]->sct_change_count;
   ++change_count;
   UpdateSpotRadius();
}

//----------------------------

// LS3DF 0x10020c30
void I3D_light::SetCone(float inner, float outer){
   cone_in = inner;
   cone_out = outer;
   float co = (float)cos(outer * .5);
   cos_cone_out = co;
   float ci = (float)cos(inner * .5);
   cos_cone_in = ci;
   float d = ci - co;
   if(d > 0.0f)
      cone_k = 1.0f / d;
   else
      cone_k = 0.0f;
   for(int i = light_sectors.size(); i--; )
      ++light_sectors[i]->sct_change_count;
   ++change_count;
   UpdateSpotRadius();
}

//----------------------------

                              //not 100%: other instruction order in the point light case and in
                              // the first spot Normalize; in the fog case LS3DF keeps FRMF_ON in
                              // bl and the sector index in ebp (we: ebx). The fog test is
                              // written out: IsFogType here takes inline budget that LS3DF gives
                              // to the Square of the directional Normalize
// LS3DF 0x10020d10
void I3D_light::UpdateV(){
   ++change_count;
   int i;
   for(i = 0; i < light_sectors.size(); i++)
      ++light_sectors[i]->sct_change_count;

   switch(ltype){
   case I3DLIGHT_POINT:
      world_pos = (const S_vector&)GetMatrix().m[3];
      range_n_scaled = range_n * unknown_114;
      range_f_scaled = range_f * unknown_114;
      range_f_scaled_2 = range_f_scaled * range_f_scaled;
      range_delta = range_f_scaled - range_n_scaled;
      break;

   case I3DLIGHT_SPOT:
      {
         world_pos = (const S_vector&)GetMatrix().m[3];
         S_vector dir = (const S_vector&)GetMatrix().m[2];
         dir.Normalize();
         world_dir = dir;
         range_n_scaled = range_n * unknown_114;
         range_f_scaled = range_f * unknown_114;
         range_f_scaled_2 = range_f_scaled * range_f_scaled;
         range_delta = range_f_scaled - range_n_scaled;

         float co = (float)cos(cone_out * .5);
         cos_cone_out = co;
         float ci = (float)cos(cone_in * .5);
         cos_cone_in = ci;
         float d = ci - co;
         if(d > 0.0f)
            cone_k = 1.0f / d;
         else
            cone_k = 0.0f;

         spot_radius_scaled = spot_radius * unknown_114;
         S_vector z = (const S_vector&)GetMatrix().m[2];
         z.Normalize();
         spot_pos = (const S_vector&)GetMatrix().m[3] + z * spot_radius_scaled;
      }
      break;

   case I3DLIGHT_DIRECTIONAL:
      {
         S_vector dir = (const S_vector&)GetMatrix().m[2];
         dir.Normalize();
         world_dir = dir;
      }
      break;

   case I3DLIGHT_FOG:
   case I3DLIGHT_FOG_EXP:
   case I3DLIGHT_FOG_EXP2:
                              //fog ranges are in percent
      range_n_scaled = range_n * .01;
      range_f_scaled = range_f * .01;
      if(frm_flags & FRMF_ON){
         for(i = 0; i < light_sectors.size(); i++)
            light_sectors[i]->fog_light = this;
      }else{
                              //the sectors that used this light take their first fog light that is on
         for(i = 0; i < light_sectors.size(); i++){
            I3D_sector *sct = light_sectors[i];
            if(sct->fog_light != this)
               continue;
            sct->fog_light = NULL;
            I3D_light **lights = sct->lights.begin();
            for(int j = sct->lights.size(); j--; lights++){
               I3D_light *lp = *lights;
               if((lp->frm_flags & FRMF_ON) &&
                  (lp->ltype == I3DLIGHT_FOG || lp->ltype == I3DLIGHT_FOG_EXP || lp->ltype == I3DLIGHT_FOG_EXP2)){
                  sct->fog_light = lp;
                  break;
               }
            }
         }
      }
      break;
   }
}

//----------------------------

// LS3DF 0x10021400
void I3D_light::SetOn(bool on){
   if(on){
      if(frm_flags & FRMF_ON)
         return;
      frm_flags |= FRMF_ON;
   }else{
      if(!(frm_flags & FRMF_ON))
         return;
      frm_flags &= ~FRMF_ON;
   }
   UpdateV();
}

//----------------------------

// LS3DF 0x10021440
void I3D_light::SetMode(unsigned int m){
   if(mode == m)
      return;
   mode = m;
   for(int i = light_sectors.size(); i--; )
      ++light_sectors[i]->sct_change_count;
   ++change_count;
}

//----------------------------

                              //not 100%: VC6 pushes ESI later (after the NULL test); same logic
// LS3DF 0x10021490
LS3D_RESULT I3D_light::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   const I3D_light *lp = (const I3D_light*)src;
   if(lp->type == FRAME_LIGHT){
      color = lp->color;
      ltype = lp->ltype;
      power = lp->power;
      range_n = lp->range_n;
      range_f = lp->range_f;
      cone_in = lp->cone_in;
      cone_out = lp->cone_out;
      UpdateV();
   }
   return I3D_OK;
}

//----------------------------
                              //LS3DF has no own code: folded with the other empty functions (linker)
// LS3DF 0x10088540
void I3D_light::SaveImage(){
}

//----------------------------

// LS3DF 0x10021530
void I3D_light::LoadImage(){
   I3D_frame::LoadImage();
                              //mode, ltype, power, color, ranges and cone
   dtaRead(LoadImageHandle, &mode, (char*)&world_pos - (char*)&mode);
}

//----------------------------
