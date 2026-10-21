#include "ISnd\IS_driver.h"
#include "ISnd\IS_3Dlistener.h"
#include "ISnd\IS_3Dsound.h"
#include "ISnd\IS_source.h"
#include "eax\eax.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_sound.h"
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
   eax_property_set = NULL;
   ds_property = NULL;
   h_eax_ac3 = NULL;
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

// LS3DF 0x1007b740
void ISND_driver::Close(){
   if(sources.size() > 0){
      dbgPrintf("Unreleased sound sources: %i", sources.size());
      for(int i = 0; i < sources.size(); i++)
         dbgPrintf("\t\t%s", sources[i]->GetFileName());
   }
   if(lpDS8){
      if(eax_ac3){
         delete eax_ac3;
         eax_ac3 = NULL;
      }
      if(h_eax_ac3){
         FreeLibrary(h_eax_ac3);
         h_eax_ac3 = NULL;
      }
      if(ds_listener8){
         ds_listener8->Release();
         ds_listener8 = NULL;
      }
      if(eax_property_set){
         eax_property_set->Release();
         eax_property_set = NULL;
      }
      if(ds_property){
         ds_property->Release();
         ds_property = NULL;
      }
      if(lpDSP){
         lpDSP->Release();
         lpDSP = NULL;
      }
      lpDS8->Release();
      lpDS8 = NULL;
   }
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

                              //not 100%: LS3DF places the 1.0 case before the 0.0 case (same values)
// LS3DF 0x1007b8a0
LS3D_RESULT ISND_driver::SetVolume(float vol){
   if(!ISndIsInit || IsAbsMrgZero(vol - volume))
      return I3D_OK;
   volume = vol < 1.0f ? (vol > 0.0f ? vol : 0.0f) : 1.0f;
                              //the playing sounds take the new volume at their next update
   for(int i = pI3DDriver->sounds.size(); i--; ){
      I3D_sound *snd = (I3D_sound*)pI3DDriver->sounds[i];
      if(snd->IsPlaying(false))
         snd->snd_flags |= SNDF_UPDATEVOLUME;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b950
LS3D_RESULT ISND_driver::GetCaps(unsigned int *const caps) const{
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b960
ISND_source *ISND_driver::CreateSource(){
   return new ISND_source;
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

// LS3DF 0x1007ba00
ISND_sound *ISND_driver::CreateSound(){
   return new ISND_sound;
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

// LS3DF 0x1007baa0
ISND_3Dsound *ISND_driver::Create3DSound(){
   return new ISND_3Dsound;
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

                              //original bug: when ds_property exists already, buf and buf8 are released
                              // without being set (not reached: InitDSound calls it once, after Create)
// LS3DF 0x1007bc10
int ISND_driver::m_CreatePropertySet(){
   if(!lpDS8)
      return 0;
   if(!eax_property_set){
      IDirectSoundBuffer *buf;
      IDirectSoundBuffer8 *buf8;
      if(!ds_property){
                              //a small 3D buffer in hardware, only to get the property set
         WAVEFORMATEX wfx;
         memset(&wfx, 0, sizeof(wfx));
         wfx.wFormatTag = WAVE_FORMAT_PCM;
         wfx.nChannels = 1;
         DSBUFFERDESC desc;
         memset(&desc, 0, sizeof(desc));
         desc.lpwfxFormat = &wfx;
         wfx.nSamplesPerSec = 22050;
         wfx.wBitsPerSample = 16;
         wfx.nBlockAlign = 2;
         wfx.nAvgBytesPerSec = 44100;
         desc.dwSize = sizeof(desc);
         desc.dwFlags = DSBCAPS_STATIC | DSBCAPS_LOCHARDWARE | DSBCAPS_CTRL3D;
         desc.dwBufferBytes = 64;
         if(lpDS8->CreateSoundBuffer(&desc, &buf, NULL) != DS_OK)
            return 0;
         if(FAILED(buf->QueryInterface(IID_IDirectSoundBuffer8, (void**)&buf8))){
            buf->Release();
            return 0;
         }
         if(FAILED(buf8->QueryInterface(IID_IDirectSound3DBuffer, (void**)&ds_property))){
            buf->Release();
            buf8->Release();
            return 0;
         }
      }
      buf->Release();
      buf8->Release();
      if(FAILED(ds_property->QueryInterface(IID_IKsPropertySet, (void**)&eax_property_set))){
         ds_property->Release();
         ds_property = NULL;
         return 0;
      }
   }
   flags |= ISNDF_SOUND_MANAGEMENT;
   if(!(flags & ISNDF_NO_EAX)){
                              //EAX 3 needs both listener and buffer properties (get and set)
      DWORD support;
      if(SUCCEEDED(eax_property_set->QuerySupport(DSPROPSETID_EAX30_ListenerProperties,
         DSPROPERTY_EAXLISTENER_ALLPARAMETERS, &support)) &&
         (support & KSPROPERTY_SUPPORT_GET) && (support & KSPROPERTY_SUPPORT_SET)){
         if(SUCCEEDED(eax_property_set->QuerySupport(DSPROPSETID_EAX30_BufferProperties,
            DSPROPERTY_EAXLISTENER_ALLPARAMETERS, &support)) &&
            (support & KSPROPERTY_SUPPORT_GET) && (support & KSPROPERTY_SUPPORT_SET)){
            flags |= ISNDF_EAX3;
            dbgPrintf("*** FULL EAX 3.0 available ***");
            long room = -10000;
            eax_property_set->Set(DSPROPSETID_EAX30_ListenerProperties, DSPROPERTY_EAXLISTENER_ROOM, NULL, 0,
               &room, sizeof(room));
         }
      }
   }
   return 1;
}

//----------------------------

// LS3DF 0x1007be20
bool ISND_driver::InitDSound(void *hwnd, int mix_frequency, int num_channels, int bits_per_second,
   unsigned int flags){
   this->flags = flags;
   if(flags & ISNDF_NO_EAX){
      if(FAILED(DirectSoundCreate8(NULL, &lpDS8, NULL)))
         return false;
   }else{
      CoInitialize(NULL);
      HRESULT hr = CoCreateInstance(CLSID_EAXDirectSound8, NULL, CLSCTX_INPROC_SERVER, IID_IDirectSound8,
         (void**)&lpDS8);
      if(FAILED(hr)){
         dbgPrintf("WARNING! EAX Unified was NOT FOUND !");
         if(FAILED(DirectSoundCreate8(NULL, &lpDS8, NULL)))
            return false;
      }else
                              //original bug: the EAX object is not released before it is replaced
      if(FAILED(lpDS8->Initialize(NULL))){
         if(FAILED(DirectSoundCreate8(NULL, &lpDS8, NULL)))
            return false;
      }
   }
                              //frequency range of the secondary buffers
   DSCAPS caps;
   memset(&caps, 0, sizeof(caps));
   caps.dwSize = sizeof(caps);
   lpDS8->GetCaps(&caps);
   max_frequency = caps.dwMaxSecondarySampleRate;
   min_frequency = caps.dwMinSecondarySampleRate;
   if(caps.dwMinSecondarySampleRate == caps.dwMaxSecondarySampleRate || caps.dwMinSecondarySampleRate > 10000 ||
      !caps.dwMinSecondarySampleRate || caps.dwMaxSecondarySampleRate < 40000){
      dbgPrintf("Your soundcard claims WRONG frequency bounds !! Minimal frequency: %iHz, Maximal frequency: %iHz",
         caps.dwMinSecondarySampleRate, caps.dwMaxSecondarySampleRate);
      min_frequency = 10000;
   }
   if(min_frequency < 8000)
      min_frequency = 8000;
   if(max_frequency < 44000)
      max_frequency = 44000;
   if(!(this->flags & ISNDF_NO_HARDWARE)){
      snd_num_channels = caps.dwFreeHw3DAllBuffers;
      dbgPrintf("*** Sound management: %i free 3D channels claimed.", snd_num_channels);
      if(snd_num_channels > 35)
         snd_num_channels = 30;
      if(!(this->flags & ISNDF_NO_HARDWARE))
         m_CreatePropertySet();
   }
   if(FAILED(lpDS8->SetCooperativeLevel((HWND)hwnd, DSSCL_PRIORITY)))
      return false;
                              //primary buffer and listener
   DSBUFFERDESC desc;
   memset(&desc, 0, sizeof(desc));
   desc.dwSize = sizeof(desc);
   desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
   if(FAILED(lpDS8->CreateSoundBuffer(&desc, &lpDSP, NULL)))
      return false;
   if(InitBuffer(mix_frequency, num_channels, bits_per_second) != I3D_OK)
      return false;
   if(FAILED(lpDSP->QueryInterface(IID_IDirectSound3DListener, (void**)&ds_listener8)))
      return false;
   if(eax_property_set && (this->flags & ISNDF_EAX3)){
                              //EAX 3 default room ("generic" environment)
      S_eax3_listener_properties props;
      props.ulEnvironment = EAX_ENVIRONMENT_UNDEFINED;
      props.ulFlags = EAXLISTENERFLAGS_DEFAULT;
      props.flEnvironmentSize = 7.5f;
      props.lRoomLF = 0;
      props.lRoomHF = -100;
      props.flDecayTime = 1.49f;
      props.flDecayHFRatio = .83f;
      props.lReflections = -2602;
      props.flReflectionsDelay = .007f;
      props.lReverb = 200;
      props.flReverbDelay = .011f;
      props.flEnvironmentDiffusion = 1.0f;
      props.flDecayLFRatio = 1.0f;
      props.lRoom = -10000;
      props.flEchoTime = .25f;
      props.flEchoDepth = 0.0f;
      props.flModulationTime = .25f;
      props.flModulationDepth = 0.0f;
      props.flRoomRolloffFactor = 0.0f;
      props.flAirAbsorptionHF = -5.0f;
      props.flHFReference = 5000.0f;
      props.flLFReference = 250.0f;
      props.vReflectionsPan.x = 0.0f;
      props.vReflectionsPan.y = 0.0f;
      props.vReflectionsPan.z = 0.0f;
      props.vReverbPan.x = 0.0f;
      props.vReverbPan.y = 0.0f;
      props.vReverbPan.z = 0.0f;
      eax_property_set->Set(DSPROPSETID_EAX30_ListenerProperties, DSPROPERTY_EAXLISTENER_ALLPARAMETERS, NULL, 0,
         &props, sizeof(props));
   }
   if(flags & ISNDF_SPEAKERS_HEADPHONES){
      lpDS8->SetSpeakerConfig(DSSPEAKER_HEADPHONE);
      dbgPrintf("*** Speaker configuration: STEREO HEADPHONES");
   }else
   if(flags & ISNDF_SPEAKERS_QUAD){
      lpDS8->SetSpeakerConfig(DSSPEAKER_QUAD);
      dbgPrintf("*** Speaker configuration: QUADRAPHONIC SPEAKERS");
   }else
   if(flags & ISNDF_SPEAKERS_5_1){
      lpDS8->SetSpeakerConfig(DSSPEAKER_5POINT1);
      dbgPrintf("*** Speaker configuration: 5.1 SURROUND SOUND SPEAKERS");
   }else
   if(flags & ISNDF_SPEAKERS_STEREO){
      lpDS8->SetSpeakerConfig(DSSPEAKER_STEREO);
      dbgPrintf("*** Speaker configuration: STEREO SPEAKERS");
   }else
      dbgPrintf("*** Speaker configuration: CURRENT WINDOWS SPEAKER CONFIGURATION");
   return true;
}

//----------------------------

// LS3DF 0x1007c1f0
LS3D_RESULT ISND_driver::Init(void *hwnd, int mix_frequency, int num_channels, int bits_per_second,
   unsigned int flags){
   if(!InitDSound(hwnd, mix_frequency, num_channels, bits_per_second, flags))
      return I3DERR_GENERIC;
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
