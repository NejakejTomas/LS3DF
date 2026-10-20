#include "ISnd\IS_driver.h"
#include "ISnd\IS_3Dlistener.h"
#include <string.h>

bool ISndIsInit;

//----------------------------

// LS3DF 0x1007b690
ISND_driver::ISND_driver():
   sources(32)
{
   unknown_08 = 1;
   unknown_0c = 0;
   unknown_10 = 0;
   unknown_14 = 0;
   unknown_18 = 0;
   unknown_1c = 0;
   eax_ac3 = NULL;
   lpDSP = NULL;
   ds_listener8 = NULL;
   volume = 0.0f;
   unknown_30 = 0;
   unknown_04 = 0;
   unknown_50 = 0;
   unknown_54 = 0;
}

//----------------------------

// LS3DF 0x1007b6e0
ISND_driver::~ISND_driver(){
   if(ISndIsInit)
      dbgPrintf("!! ISND was initialised, but not closed");
}

//----------------------------

// LS3DF 0x1007b810
LS3D_RESULT ISND_driver::InitBuffer(int mix_frequency, int num_channels, int bits_per_second){
   WAVEFORMATEX pcmwf;
   memset(&pcmwf, 0, sizeof(pcmwf));
   pcmwf.wFormatTag = WAVE_FORMAT_PCM;
   pcmwf.nChannels = (WORD)num_channels;
   pcmwf.nSamplesPerSec = mix_frequency;
   pcmwf.wBitsPerSample = (WORD)bits_per_second;
   pcmwf.nBlockAlign = (WORD)(pcmwf.wBitsPerSample / 8 * pcmwf.nChannels);
   pcmwf.nAvgBytesPerSec = pcmwf.nSamplesPerSec * pcmwf.nBlockAlign;
   pcmwf.cbSize = 0;
   HRESULT hr = lpDSP->SetFormat(&pcmwf);
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_INVALIDPARAMS;
}

//----------------------------

// LS3DF 0x1007b9c0
LS3D_RESULT ISND_driver::CreateSource(ISND_source **ret){
   if(!ret)
      return I3DERR_INVALIDPARAMS;
   *ret = CreateSource();
   return *ret ? I3D_OK : I3DERR_OUTOFMEM;
}

//----------------------------

// LS3DF 0x1007ba60
LS3D_RESULT ISND_driver::CreateSound(ISND_sound **ret){
   if(!ret)
      return I3DERR_INVALIDPARAMS;
   *ret = CreateSound();
   return *ret ? I3D_OK : I3DERR_OUTOFMEM;
}

//----------------------------

// LS3DF 0x1007bb00
LS3D_RESULT ISND_driver::Create3DSound(ISND_3Dsound **ret){
   if(!ret)
      return I3DERR_INVALIDPARAMS;
   *ret = Create3DSound();
   return *ret ? I3D_OK : I3DERR_OUTOFMEM;
}

//----------------------------

// LS3DF 0x1007bb40
ISND_3Dlistener *ISND_driver::CreateListener(){
   ISND_3Dlistener *listener = new ISND_3Dlistener;
   if(!listener)
      return NULL;
   if(ds_listener8)
      ds_listener8->GetAllParameters(&listener->ds_data);
   return listener;
}

//----------------------------

// LS3DF 0x1007bbd0
LS3D_RESULT ISND_driver::CreateListener(ISND_3Dlistener **ret){
   if(!ret)
      return I3DERR_INVALIDPARAMS;
   *ret = CreateListener();
   return *ret ? I3D_OK : I3DERR_OUTOFMEM;
}

//----------------------------

// LS3DF 0x1007c240
LS3D_RESULT ISND_driver::Init(ISND_INIT *init){
   if(!init)
      return I3DERR_INVALIDPARAMS;
   return Init(init->hwnd, init->mix_frequency, init->num_channels, init->bits_per_second, init->flags);
}

//----------------------------
