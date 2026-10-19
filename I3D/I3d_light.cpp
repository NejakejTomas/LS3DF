#include "I3D\I3d_light.h"

                              //workaround until I3D_sector is declared: its counter at +0x140 (first member
                              //after I3D_frame) is incremented when a light in the sector changes
inline void IncSectorLightChange(I3D_sector *sct){ ++*(int*)((char*)sct + 0x140); }

//----------------------------

// LS3DF 0x10020930
void I3D_light::SetColor(const S_vector &c){
   color = c;
   scaled_color = color * power;
   for(int i = light_sectors.size(); i--; )
      IncSectorLightChange(light_sectors[i]);
   ++change_count;
}

//----------------------------

// LS3DF 0x10020a90
void I3D_light::SetPower(float p){
   power = p;
   scaled_color = color * power;
   for(int i = light_sectors.size(); i--; )
      IncSectorLightChange(light_sectors[i]);
   ++change_count;
}

//----------------------------

// LS3DF 0x10021440
void I3D_light::SetMode(unsigned int m){
   if(mode == m)
      return;
   mode = m;
   for(int i = light_sectors.size(); i--; )
      IncSectorLightChange(light_sectors[i]);
   ++change_count;
}

//----------------------------
