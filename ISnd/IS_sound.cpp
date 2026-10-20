#include "ISnd\IS_sound.h"
#include "ISnd\IS_source.h"
#include "ISnd\IS_driver.h"

//----------------------------

// LS3DF 0x1007c6d0
void TraceDSErrors(HRESULT hr){
   switch(hr){
   case DSERR_NOINTERFACE: dbgPrintf("TraceDSErrors() - DSERR_NOINTERFACE"); break;
   case DSERR_UNSUPPORTED: dbgPrintf("TraceDSErrors() - DSERR_UNSUPPORTED"); break;
   case DSERR_GENERIC: dbgPrintf("TraceDSErrors() - DSERR_GENERIC"); break;
   case DSERR_NOAGGREGATION: dbgPrintf("TraceDSErrors() - DSERR_NOAGGREGATION"); break;
   case DSERR_ACCESSDENIED: dbgPrintf("TraceDSErrors() - DSERR_ACCESSDENIED"); break;
   case DSERR_ALLOCATED: dbgPrintf("TraceDSErrors() - DSERR_ALLOCATED"); break;
   case DSERR_INVALIDPARAM: dbgPrintf("TraceDSErrors() - DSERR_INVALIDPARAM"); break;
   case DSERR_OUTOFMEMORY: dbgPrintf("TraceDSErrors() - DSERR_OUTOFMEMORY"); break;
   case DSERR_CONTROLUNAVAIL: dbgPrintf("TraceDSErrors() - DSERR_CONTROLUNAVAIL"); break;
   case DSERR_ALREADYINITIALIZED: dbgPrintf("TraceDSErrors() - DSERR_ALREADYINITIALIZED"); break;
   case DSERR_BADFORMAT: dbgPrintf("TraceDSErrors() - DSERR_BADFORMAT"); break;
   case DSERR_BUFFERLOST: dbgPrintf("TraceDSErrors() - DSERR_BUFFERLOST"); break;
   case DSERR_INVALIDCALL: dbgPrintf("TraceDSErrors() - DSERR_INVALIDCALL"); break;
   case DSERR_NODRIVER: dbgPrintf("TraceDSErrors() - DSERR_NODRIVER"); break;
   case DSERR_OTHERAPPHASPRIO: dbgPrintf("TraceDSErrors() - DSERR_OTHERAPPHASPRIO"); break;
   case DSERR_PRIOLEVELNEEDED: dbgPrintf("TraceDSErrors() - DSERR_PRIORLEVELNEEDED"); break;
   case DSERR_UNINITIALIZED: dbgPrintf("TraceDSErrors() - DSERR_UNINITIALIZED"); break;
   }
}

//----------------------------

// LS3DF 0x1007d040
unsigned int ISND_sound::GetCurrTime() const{
   if(!lpDSB8)
      return 0;
   DWORD ppos;
   lpDSB8->GetCurrentPosition(&ppos, NULL);
   return (unsigned int)(ppos / source->bytes_per_msec);
}

//----------------------------

// LS3DF 0x1007d240
LS3D_RESULT ISND_sound::SetVolumeLOG(int volume){
   if((snd_flags&SNDF_NO_VOLUME) || !lpDSB8)
      return I3DERR_GENERIC;
   int v = volume - (int)(log(pISndDriver->volume) * -866.0);
   if(v < DSBVOLUME_MIN)
      v = DSBVOLUME_MIN;
   else
   if(v > DSBVOLUME_MAX)
      v = DSBVOLUME_MAX;
   lpDSB8->SetVolume(v);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d340
LS3D_RESULT ISND_sound::SetPanning(float panning){
   if((snd_flags&SNDF_NO_PANNING) || !lpDSB8)
      return I3DERR_GENERIC;
   int pan;
   if(IsAbsMrgZero(panning))
      pan = 0;
   else{
      pan = (int)(log(panning) * 866.0);
      if(pan > DSBPAN_RIGHT)
         pan = DSBPAN_RIGHT;
      else
      if(pan < DSBPAN_LEFT)
         pan = DSBPAN_LEFT;
   }
   lpDSB8->SetPan(pan);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d3e0
bool ISND_sound::IsPlaying() const{
   if(!lpDSB8)
      return false;
   DWORD status;
   lpDSB8->GetStatus(&status);
   return (status&DSBSTATUS_PLAYING) ? true : false;
}
