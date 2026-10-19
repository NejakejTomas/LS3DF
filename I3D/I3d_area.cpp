#include "I3D\I3d_area.h"

//----------------------------

// LS3DF 0x10005250
void I3D_area::SetSwitchFadeTime(unsigned int time){
   switch_fade_time = (time > 1) ? time : 1;
}

//----------------------------
