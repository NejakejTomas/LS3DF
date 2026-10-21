#include "ISnd\IS_driver.h"
#include "ISnd\IS_3Dlistener.h"
#include "ISnd\IS_sound.h"
#include "ISnd\IS_source.h"
#include <string.h>
#include <mmsystem.h>

bool ISndIsInit;              //LS3DF 0x101c62dc

//----------------------------

// LS3DF 0x1007b690
ISND_driver::ISND_driver():
   sources(32)
{
   unknown_08 = 1;
   lpDS8 = NULL;
   unknown_10 = 0;
   unknown_14 = 0;
   unknown_18 = 0;
   unknown_1c = 0;
   eax_ac3 = NULL;
   lpDSP = NULL;
   ds_listener8 = NULL;
   volume = 0.0f;
   flags = 0;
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

// LS3DF 0x1007b730
bool ISND_driver::IsInit() const{
   return ISndIsInit;
}

//----------------------------

//mocked (sound is not needed yet, see docs/game-run.md): nothing to release, because Init creates no DirectSound
// objects
// LS3DF mock 0x1007b740
void ISND_driver::Close(){
   ISndIsInit = false;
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

//mocked (sound is not needed yet, see docs/game-run.md): LS3DF calls InitDSound (0x1007be20) and returns an
// error if it fails; the stub creates no DirectSound objects and always succeeds (on failure Mafia shows an "Init error" box)
// LS3DF mock 0x1007c1f0
LS3D_RESULT ISND_driver::Init(void *hwnd, int mix_frequency, int num_channels, int bits_per_second,
   unsigned int flags){
   this->flags = flags;
   unknown_04 = (int)hwnd;
   ISndIsInit = true;
   volume = 1.0f;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007c240
LS3D_RESULT ISND_driver::Init(ISND_INIT *init){
   if(!init)
      return I3DERR_INVALIDPARAMS;
   return Init(init->hwnd, init->mix_frequency, init->num_channels, init->bits_per_second, init->flags);
}

//----------------------------

int snd_num_channels;                     //LS3DF 0x101c62e0
C_list<S_snd_playing> snd_playing(64);    //LS3DF 0x101c6300
C_list<S_snd_waiting> snd_waiting(512);   //LS3DF 0x101c62e4

//----------------------------

//not 100%: LS3DF copies the frequency to the stack with fld/fstp (ours: mov; getter, local, double, helper
// with a float parameter tried), so its frame is 4 bytes bigger; register roles in the priority loop differ.
// Same logic
// LS3DF 0x1007c340
void UpdateSoundManagement(){
   if(!snd_num_channels || !(pISndDriver->flags&ISNDF_SOUND_MANAGEMENT))
      return;
   DWORD time = timeGetTime();
                              //free the channels of sounds that ended (a looping sound never ends)
   for(int i = snd_playing.size(); i--; ){
      if(snd_playing[i].loop)
         continue;
      DWORD status;
      snd_playing[i].lpDSB8->GetStatus(&status);
      if(status&DSBSTATUS_PLAYING){
         if(time - snd_playing[i].start_time < snd_playing[i].snd->GetSource()->GetPlayTime())
            continue;
         snd_playing[i].lpDSB8->Stop();
      }
      snd_playing.fast_remove(i);
   }
   if(!snd_waiting.size())
      return;
                              //drop waiting sounds which would have ended by now (the last one is not
                              // checked; play_pos is in bytes, but it is added to milliseconds)
   for(i = snd_waiting.size() - 1; i--; ){
      if(snd_waiting[i].loop)
         continue;
      ISND_source *src = snd_waiting[i].snd->GetSource();
      float frequency = snd_waiting[i].snd->GetFrequency();
      float curr_time = (float)(snd_waiting[i].play_pos - snd_waiting[i].wait_time + time);
      if(src->GetPlayTime() / frequency <= curr_time)
         snd_waiting.fast_remove(i);
   }
   if(snd_num_channels <= snd_playing.size())
      return;
                              //play the waiting sound with the highest priority
   int best = snd_waiting.size() - 1;
   for(i = best; i--; ){
      if(snd_waiting[i].priority > snd_waiting[best].priority ||
         (snd_waiting[i].priority == snd_waiting[best].priority &&
         snd_waiting[i].snd->GetVolume() > snd_waiting[best].snd->GetVolume()))
         best = i;
   }
   S_snd_playing *playing = snd_playing.push_back();
   playing->snd = snd_waiting[best].snd;
   playing->lpDSB8 = snd_waiting[best].lpDSB8;
   playing->priority = snd_waiting[best].priority;
   playing->loop = snd_waiting[best].loop;
   playing->start_time = time;
   if(snd_waiting[best].loop){
      ISND_source *src = snd_waiting[best].snd->GetSource();
      DWORD curr_time = (snd_waiting[best].play_pos - snd_waiting[best].wait_time + time) %
         (DWORD)(src->GetPlayTime() / snd_waiting[best].snd->GetFrequency());
      snd_waiting[best].snd->SetCurrTime(curr_time);
      playing->start_time -= curr_time;
      snd_waiting[best].lpDSB8->Play(0, 0, DSBPLAY_LOOPING);
   }else{
      DWORD curr_time = snd_waiting[best].play_pos - snd_waiting[best].wait_time + time;
      snd_waiting[best].snd->SetCurrTime(curr_time);
      playing->start_time -= curr_time;
      snd_waiting[best].lpDSB8->Play(0, 0, 0);
   }
   snd_waiting.fast_remove(best);
}

//----------------------------
