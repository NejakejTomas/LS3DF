#include "ISnd\IS_source.h"

//----------------------------

// LS3DF 0x1007d8c0
bool ISND_source::IsOpen() const{
   return (wf.size > 0) ? true : false;
}

//----------------------------

// LS3DF 0x1007d910
LS3D_RESULT ISND_source::GetFormat(S_wave_format *format){
   *format = wf;
   return I3D_OK;
}
