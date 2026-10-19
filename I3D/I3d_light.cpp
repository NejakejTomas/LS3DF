#include "I3D\I3d_light.h"
#include "I3D\I3d_sector.h"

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
