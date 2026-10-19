#include "I3D\I3d_sound.h"

//----------------------------

// LS3DF 0x100581d0
void I3D_sound::GetRange(float &r1, float &r2, float &r3, float &r4) const{
   r1 = range_1;
   r2 = range_2;
   r3 = range_3;
   r4 = range_4;
}

//----------------------------
