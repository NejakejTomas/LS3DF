#include "ISnd\IS_source.h"

//----------------------------

                              //not 100%: LS3DF sets up an exception frame here (no state changes); we don't
// LS3DF 0x1007d430
ISND_source::ISND_source():
   lpDSB8(NULL)
{
   ref = 1;
   wf.Clear();
   bytes_per_msec = 0;
}

//----------------------------

// LS3DF 0x1007d8c0
bool ISND_source::IsOpen() const{
   return (wf.size > 0) ? true : false;
}

//----------------------------

// LS3DF 0x1007d8d0
unsigned int ISND_source::GetPlayTime() const{
   if(!wf.size)
      return 0;
   return (unsigned int)(wf.size / bytes_per_msec);
}

//----------------------------

// LS3DF 0x1007d910
LS3D_RESULT ISND_source::GetFormat(S_wave_format *format){
   *format = wf;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d940
LS3D_RESULT ISND_source::Lock(void **area){
   HRESULT hr = lpDSB8->Lock(0, 0, &save_lock_ptr1, &save_lock_size1, NULL, NULL, DSBLOCK_ENTIREBUFFER);
   if(FAILED(hr))
      return I3DERR_GENERIC;
   *area = save_lock_ptr1;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d980
LS3D_RESULT ISND_source::Unlock(){
   HRESULT hr = lpDSB8->Unlock(save_lock_ptr1, save_lock_size1, NULL, 0);
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_GENERIC;
}
