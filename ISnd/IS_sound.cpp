#include "ISnd\IS_sound.h"
#include "ISnd\IS_source.h"
#include "ISnd\IS_driver.h"
#include <mmsystem.h>

                              //sound management (LS3DF: at the start of this file, after the end of IS_driver.obj;
                              // LS3D has no sound management)
// LS3DF 0x1007c2a0 `dynamic initializer for 'snd_playing''
C_list<S_snd_playing> snd_playing(64);    //LS3DF 0x101c6300
// LS3DF 0x1007c2f0 `dynamic initializer for 'snd_waiting''
C_list<S_snd_waiting> snd_waiting(512);   //LS3DF 0x101c62e4

//----------------------------

                              //ours (todo): 22 unused locals (8 to 38 work) open one more block of c2's
                              // local symbol records, so the priority loop's offset temporary gets a number
                              // that puts snd_waiting's base first in [ecx+esi] as LS3DF (docs/codegen.md,
                              // "`[reg+reg]` order read from c2"); what the original had there is not known
static inline void SoundManagementPad(){
   int pad0 = 0, pad1 = 0, pad2 = 0, pad3 = 0, pad4 = 0, pad5 = 0, pad6 = 0, pad7 = 0, pad8 = 0, pad9 = 0, pad10 = 0;
   int pad11 = 0, pad12 = 0, pad13 = 0, pad14 = 0, pad15 = 0, pad16 = 0, pad17 = 0, pad18 = 0, pad19 = 0, pad20 = 0,
      pad21 = 0;
}

// LS3DF 0x1007c340
void UpdateSoundManagement(){
   SoundManagementPad();
   if(!snd_num_channels || !(pISndDriver->flags&ISNDF_SOUND_MANAGEMENT))
      return;
   DWORD time = timeGetTime();
   DWORD status;
                              //free the channels of sounds that ended (a looping sound never ends)
   for(int i = snd_playing.size(); i--; ){
      if(snd_playing[i].loop)
         continue;
      snd_playing[i].lpDSB8->GetStatus(&status);
      if(!(status&DSBSTATUS_PLAYING)){
         snd_playing.fast_remove(i);
         continue;
      }
      if(time - snd_playing[i].start_time < snd_playing[i].snd->GetSource()->GetPlayTime())
         continue;
      snd_playing[i].lpDSB8->Stop();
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
                              //(float)(double): LS3DF copies the frequency through the FPU (a guess, todo;
                              // a plain float copy gives mov)
      float frequency = (float)(double)snd_waiting[i].snd->GetFrequency();
      float curr_time = (float)(snd_waiting[i].play_pos - snd_waiting[i].wait_time + time);
      if(src->GetPlayTime() / frequency <= curr_time)
         snd_waiting.fast_remove(i);
   }
   if(snd_num_channels <= snd_playing.size())
      return;
                              //play the waiting sound with the highest priority
   int best = snd_waiting.size() - 1;
   for(i = snd_waiting.size() - 1; i--; ){
      S_snd_waiting &sw = snd_waiting[i], &sb = snd_waiting[best];
      if(sw.priority > sb.priority || (sw.priority == sb.priority && sw.snd->GetVolume() > sb.snd->GetVolume()))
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
      float frequency = (float)(double)snd_waiting[best].snd->GetFrequency();
      DWORD curr_time = (snd_waiting[best].play_pos - snd_waiting[best].wait_time + time) %
         (DWORD)(src->GetPlayTime() / frequency);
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

// LS3DF 0x1007c8e0
ISND_sound::ISND_sound():
   lpDSB8(NULL),
   source(NULL)
{
   ref = 1;
   frequency = 1.0f;
   volume = 1.0f;
}

//----------------------------

                              //LS3DF calls Stop through the vtable (call [vftable+0x14]); a plain Stop() is a
                              // direct call in a destructor. The original probably called an inline function
                              // that calls Stop(). The scalar deleting destructor (0x1007c910) inlines this one
                              // (/Ob2)
// LS3DF 0x1007c960
ISND_sound::~ISND_sound(){
   ISND_sound *snd = this;
   snd->Stop();
   if(lpDSB8){
      lpDSB8->Release();
      lpDSB8 = NULL;
   }
   if(source){
      source->Release();
      source = NULL;
   }
}

//----------------------------

// LS3DF 0x1007c9a0
int ISND_sound::Release(){
   if(--ref < 0){
      dbgPrintf("!! RefCount<0  this:0x%x  ISND_sound", this);
      return 0;
   }
   if(ref)
      return ref;
   delete this;
   return 0;
}

//----------------------------

// LS3DF 0x1007c9d0
LS3D_RESULT ISND_sound::Open(ISND_source *src, unsigned int flags){
   Close();
   if(!src->lpDSB8)
      return I3DERR_GENERIC;
                              //a copy of the source's buffer that shares its memory
   HRESULT hr = pISndDriver->lpDS8->DuplicateSoundBuffer(src->lpDSB8, (IDirectSoundBuffer**)&lpDSB8);
   if(FAILED(hr)){
      TraceDSErrors(hr);
      return I3DERR_GENERIC;
   }
   source = src;
   ++src->ref;
   snd_flags = flags;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007ca30
LS3D_RESULT ISND_sound::Close(){
   Stop();
   if(lpDSB8){
      lpDSB8->Release();
      lpDSB8 = NULL;
   }
   if(source){
      source->Release();
      source = NULL;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007ca70
LS3D_RESULT ISND_sound::Play(ISND_source *src, unsigned int flags){
   LS3D_RESULT ret = Open(src, flags);
   if(ret == I3D_OK)
      ret = Play(flags, 0);
   return ret;
}

//----------------------------

                              //original bug: a sound that loses its channel gets the play position of the new
                              // sound's buffer, not of its own
// LS3DF 0x1007caa0
LS3D_RESULT ISND_sound::Play(unsigned int flags, unsigned int priority){
   if(!lpDSB8)
      return I3DERR_GENERIC;
   if(!(flags & ISND_NOREWIND))
      lpDSB8->SetCurrentPosition(0);
   DWORD play_flags, play_priority;
   if(!(pISndDriver->flags & ISNDF_NO_HARDWARE) && !(snd_flags & ISND_SYSMEM)){
      if(pISndDriver->flags & ISNDF_SOUND_MANAGEMENT){
         play_flags = 0;
         play_priority = 0;
      }else{
                              //DirectSound's voice management
         play_flags = DSBPLAY_TERMINATEBY_TIME | DSBPLAY_TERMINATEBY_PRIORITY;
         play_priority = priority;
      }
      if(snd_num_channels > 0){
         int i;
                              //playing already: keep its channel
         for(i = snd_playing.size(); i--; ){
            if(snd_playing[i].snd == this){
               snd_playing[i].priority = priority;
               snd_playing[i].loop = flags & ISND_LOOP;
               snd_playing[i].start_time = timeGetTime();
               goto play;
            }
         }
         for(i = snd_waiting.size(); i--; ){
            if(snd_waiting[i].snd == this){
               snd_waiting.fast_remove(i);
               break;
            }
         }
         if(snd_num_channels <= snd_playing.size()){
                              //all channels used: take the channel of a sound that ended, or of the one with
                              // the lowest priority (if lower than this one's; the louder one of equal ones)
            S_snd_playing *lowest = NULL;
            unsigned int lowest_priority = priority;
            for(i = snd_playing.size(); i--; ){
               DWORD status;
               snd_playing[i].lpDSB8->GetStatus(&status);
               if(!(status & DSBSTATUS_PLAYING)){
                  lowest = &snd_playing[i];
                  break;
               }
               S_snd_playing &sp = snd_playing[i];
               if(sp.priority < lowest_priority ||
                  (sp.priority == lowest_priority && lowest && sp.snd->GetVolume() > lowest->snd->GetVolume())){
                  lowest_priority = sp.priority;
                  lowest = &sp;
               }
            }
            if(!lowest){
                              //no channel: wait for one
               S_snd_waiting *waiting = snd_waiting.push_back();
               waiting->loop = flags & ISND_LOOP;
               waiting->lpDSB8 = lpDSB8;
               waiting->priority = priority;
               waiting->snd = this;
               lpDSB8->GetCurrentPosition(&waiting->play_pos, NULL);
               waiting->wait_time = timeGetTime();
               return I3D_OK;
            }
                              //the sound loses its channel and waits
            S_snd_waiting *waiting = snd_waiting.push_back();
            waiting->loop = lowest->loop;
            waiting->lpDSB8 = lowest->lpDSB8;
            waiting->snd = lowest->snd;
            waiting->priority = lowest->priority;
            lpDSB8->GetCurrentPosition(&waiting->play_pos, NULL);
            waiting->wait_time = timeGetTime();
            lowest->lpDSB8->Stop();
            lowest->snd = this;
            lowest->lpDSB8 = lpDSB8;
            lowest->priority = priority;
            lowest->loop = flags & ISND_LOOP;
            lowest->start_time = waiting->wait_time;
         }else{
            S_snd_playing *playing = snd_playing.push_back();
            playing->snd = this;
            playing->lpDSB8 = lpDSB8;
            playing->priority = priority;
            playing->loop = flags & ISND_LOOP;
            playing->start_time = timeGetTime();
         }
      }
   }else{
      play_flags = 0;
      play_priority = 0;
   }
play:
                              //if it fails (no free hardware), play it in software
   if(flags & ISND_LOOP){
      if(FAILED(lpDSB8->Play(0, play_priority, play_flags | DSBPLAY_LOOPING)) &&
         FAILED(lpDSB8->Play(0, 0, DSBPLAY_LOOPING | DSBPLAY_LOCSOFTWARE)))
         return I3DERR_GENERIC;
   }else{
      if(FAILED(lpDSB8->Play(0, play_priority, play_flags)) &&
         FAILED(lpDSB8->Play(0, 0, DSBPLAY_LOCSOFTWARE)))
         return I3DERR_GENERIC;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007cf50
LS3D_RESULT ISND_sound::Stop(){
   if(!lpDSB8)
      return I3DERR_GENERIC;
   lpDSB8->Stop();
                              //free its channel (sound management)
   if(snd_num_channels > 0 && (pISndDriver->flags & ISNDF_SOUND_MANAGEMENT) &&
      !(pISndDriver->flags & ISNDF_NO_HARDWARE) && !(snd_flags & ISND_SYSMEM)){
      int i;
      for(i = snd_playing.size(); i--; ){
         if(snd_playing[i].snd == this){
            snd_playing.fast_remove(i);
            break;
         }
      }
      for(i = snd_waiting.size(); i--; ){
         if(snd_waiting[i].snd == this){
            snd_waiting.fast_remove(i);
            break;
         }
      }
   }
   return I3D_OK;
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

// LS3DF 0x1007d090
LS3D_RESULT ISND_sound::SetCurrTime(unsigned int time){
   if(!lpDSB8)
      return I3DERR_GENERIC;
                              //position in bytes, at the start of a sample (one sample back)
   int block_align = source->wave_format.nBlockAlign;
   int pos = ((int)(time * source->bytes_per_msec) / block_align - 1) * block_align;
   if(pos < 0)
      pos = 0;
   lpDSB8->SetCurrentPosition(pos);
   if(snd_num_channels > 0 && (pISndDriver->flags & ISNDF_SOUND_MANAGEMENT) &&
      !(pISndDriver->flags & ISNDF_NO_HARDWARE) && !(snd_flags & ISND_SYSMEM)){
      for(int i = snd_playing.size(); i--; ){
         if(snd_playing[i].snd == this){
            snd_playing[i].start_time = timeGetTime() - time;
            break;
         }
      }
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d160
LS3D_RESULT ISND_sound::SetVolume(float vol){
   if((snd_flags&SNDF_NO_VOLUME) || !lpDSB8)
      return I3DERR_GENERIC;
   volume = vol;
   vol *= pISndDriver->volume;
   int v;
   if(vol < MRG_ZERO)
      v = DSBVOLUME_MIN;
   else
   if(vol >= 1.0f)
      v = DSBVOLUME_MAX;
   else{
      v = (int)(log(vol) * 866.0);
      if(v < DSBVOLUME_MIN)
         v = DSBVOLUME_MIN;
   }
   lpDSB8->SetVolume(v);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d1f0
LS3D_RESULT ISND_sound::SetVolumeLOG(float vol){
   volume = vol;
   if((snd_flags&SNDF_NO_VOLUME) || !lpDSB8)
      return I3DERR_GENERIC;
   lpDSB8->SetVolume((int)((1.0f - vol * pISndDriver->volume) * -10000.0f));
   return I3D_OK;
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

// LS3DF 0x1007d2b0
LS3D_RESULT ISND_sound::SetFrequency(float freq){
   if(!(snd_flags & ISND_FREQUENCY) || !lpDSB8)
      return I3DERR_GENERIC;
                              //freq is relative to the source's frequency
   float src_frequency = (float)source->wf.samples_per_sec;
   DWORD f = (DWORD)(freq * src_frequency);
   if(f > pISndDriver->max_frequency)
      f = pISndDriver->max_frequency;
   if(f < pISndDriver->min_frequency)
      f = pISndDriver->min_frequency;
   frequency = (float)f / src_frequency;
   lpDSB8->SetFrequency(f);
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
