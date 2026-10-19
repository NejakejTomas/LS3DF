#include "ISnd\IS_sound.h"

//----------------------------

// LS3DF 0x1007d3e0
bool ISND_sound::IsPlaying() const{
   if(!lpDSB8)
      return false;
   DWORD status;
   lpDSB8->GetStatus(&status);
   return (status&DSBSTATUS_PLAYING) ? true : false;
}
