#include "I3D\I3d_sector.h"
#include <string.h>

//----------------------------

                              //not 100%: LS3DF loads the constant 250 into ecx just before its first use,
                              // we load it right after the memset
// LS3DF 0x1004e9b0
void S_sector_sound_properties::SetupDefaults(){
   memset(this, 0, sizeof(*this));
   unknown_00 = 1.0f;
   unknown_04 = .99f;
   unknown_08 = 1490;
   unknown_0c = .38421053f;
   unknown_10 = .67254543f;
   unknown_14 = 7;
   unknown_18 = .85f;
   unknown_1c = 10;
   unknown_20 = 1.0f;
   unknown_28 = .47368422f;
   unknown_2c = 0;
   unknown_50.x = 0.0f;
   unknown_50.y = 0.0f;
   unknown_50.z = 0.0f;
   unknown_5c.x = 0.0f;
   unknown_5c.y = 0.0f;
   unknown_5c.z = 0.0f;
   unknown_30 = 250;
   unknown_34 = 0;
   unknown_38 = 250;
   unknown_3c = 0;
   unknown_40 = 0;
   unknown_44 = .95f;
   unknown_48 = .21052632f;
   unknown_4c = .23469388f;
   unknown_24 = 500;
}

//----------------------------

// LS3DF 0x1004f230
LS3D_RESULT I3D_sector::SetName(const char *name){
   if(!name)
      return I3D_frame::SetName(name);
                              //sector names get the prefix "sector "
   static char sector_name[64] = "sector ";
   strncpy(sector_name + 7, name, 54);
   return I3D_frame::SetName(sector_name);
}

//----------------------------

// LS3DF 0x10050140
unsigned int I3D_sector::GetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index) const{
   switch(index){
   case 20: return (unsigned int)&sound_props.unknown_50;
   case 21: return (unsigned int)&sound_props.unknown_5c;
   }
   return ((const unsigned int*)&sound_props)[index];
}

//----------------------------

// LS3DF 0x100508b0
void I3D_sector::SetGroupBits(unsigned int bits){
   group_bits = bits;
   ++sct_change_count;
}

//----------------------------
