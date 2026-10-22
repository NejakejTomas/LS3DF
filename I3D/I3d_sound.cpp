#include "I3D\I3d_sound.h"
#include "ISnd\IS_3Dsound.h"
#include "ISnd\IS_source.h"
#include "ISnd\IS_driver.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_area.h"
#include "I3D\I3d_driver.h"
#include "I3D\render.h"
#include <string.h>
#include <new>                //operator delete is throw(): no exception states around the C_list frees

//----------------------------

// LS3DF 0x10057650
I3D_sound::I3D_sound():
   sound_sectors(32),
   sound_areas(32)
{
   type = FRAME_SOUND;
   snd_flags = 0x208f;        //SNDF_* (most names not known)
   volume = 1.0f;
   unknown_190 = 1.0f;
   frequency = 1.0f;
   range_1 = 1.0f;
   unknown_16c = 1.0f;
   range_2 = 10.0f;
   unknown_174 = 10.0f;
   range_3 = 1.0f;
   unknown_1c0 = S_vector(0.0f, 0.0f, 0.0f);
   unknown_14c = 0;
   pause_time = 0;
   start_time = 0;
   play_offset = 0;
   voice = NULL;
   snd_src = NULL;
   loop = false;
   out_vol = 0.0f;
   voice_flags = 0;
   unknown_180 = 0;
   range_4 = 0.0f;
   sound_type = I3DSOUND_NULL;
   fade_sector = NULL;
   area_switch_time = 0;
   area_fade_time = 0;
   unknown_148 = 0;
   sound_state = SNDSTATE_STOPPED;
   unknown_178 = 100.0f;
   cone_in = PI / 3.0f;
   cone_out = PI * .5f;
   area_fade = -1.0f;
   cos_cone_in = (float)cos((PI / 3.0f) * .5);
   cos_cone_out = (float)cos((PI * .5f) * .5);
}

//----------------------------

                              //LS3DF calls SetOn through the vtable; a plain SetOn() is a direct call in a
                              // destructor (see ~ISND_sound)
// LS3DF 0x100577e0
I3D_sound::~I3D_sound(){
   I3D_sound *snd = this;
   snd->SetOn(false, false);
                              //DeleteSound removes the sector (area) from our list; the loop still visits
                              // each one, as the removed slot was visited already
   I3D_sector **sct = sound_sectors.begin();
   for(int i = sound_sectors.size(); i--; ++sct)
      (*sct)->DeleteSound(this);
   I3D_area **area = sound_areas.begin();
   for(i = sound_areas.size(); i--; ++area)
      (*area)->DeleteSound(this);
   pI3DDriver->sounds.fast_pop(this);
   if(snd_src)
      snd_src->Release();
   if(voice)
      voice->Release();
}

//----------------------------

// LS3DF 0x10057940
LS3D_RESULT I3D_sound::Open(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC*, void*){
   if(!pISndDriver->IsInit())
      return I3DERR_NOTINITIALIZED;
   if(!fname)
      return I3DERR_NOFILE;
   flags |= ISND_3DBUFFER;
   if(voice){
                              //the same file is open already
      if(!strcmp(fname, snd_src->GetFileName()))
         return I3D_OK;
      if(snd_src)
         snd_src->Release();
      if(voice)
         voice->Release();
      voice = NULL;
      snd_src = NULL;
   }
                              //share a source of the same file
   for(int i = pISndDriver->sources.size(); i; ){
      ISND_source *src = pISndDriver->sources[--i];
      if(!_strcmpi(fname, src->GetFileName())){
         snd_src = src;
         ++src->ref;
         break;
      }
   }
   if(!snd_src){
      ISND_source *src = NULL;
      if(I3D_FAIL(pISndDriver->CreateSource(&src)))
         return I3DERR_GENERIC;
      if(flags & ISND_PRELOAD)
         flags |= ISND_FREQUENCY;
      if(I3D_FAIL(src->Open(fname, flags))){
         src->Release();
         return I3DERR_GENERIC;
      }
      pISndDriver->sources.push_back(src);
      snd_src = src;
   }
   voice_flags = snd_src->open_flags;
   if(I3D_FAIL(pISndDriver->Create3DSound(&voice)))
      return I3DERR_GENERIC;
   if(I3D_FAIL(voice->Open(snd_src, voice_flags)))
      return I3DERR_GENERIC;
   if(voice_flags & SNDVF_3D){
      voice->SetDistances(1e9f, 1e9f);
      SetCone(PI / 3.0f, PI * .5f);
   }else
   if(sound_type != I3DSOUND_NULL && sound_type != I3DSOUND_AMBIENT){
                              //a sound that is not 3D can only be ambient
      S_wave_format wf;
      snd_src->GetFormat(&wf);
      if(wf.num_channels > 1)
         dbgPrintf("WARNING ! I3D_sound::Open() - STEREO sound[%s] can be ambient only. Forcing to ambient type!",
            snd_src->GetFileName());
      else
         dbgPrintf("WARNING ! I3D_sound::Open() - Sound[%s], which isn't 3D, can be ambient only. "
            "Forcing to ambient type!",
            snd_src ? snd_src->GetFileName() : "???");
      SetSoundType(I3DSOUND_AMBIENT);
   }
   if(frm_flags & FRMF_ON)
      SetOn(true);
   SetCurrTime(0);
   snd_flags = SNDF_OPEN;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10057c40
bool I3D_sound::IsPlaying(bool ask_voice) const{
   if(!voice)
      return false;
   if(ask_voice)
      return voice->IsPlaying();
   if(sound_state == SNDSTATE_STOPPED)
      return false;
   unsigned int time;
                              //time played since start (or since SetCurrTime) vs. length at this frequency
   if(sound_state == SNDSTATE_3 || sound_state == SNDSTATE_4){
      if(loop || (time = timeGetTime() - pause_time,
         play_offset + time < (unsigned int)((float)GetPlayTime() / frequency)))
         return true;
      return false;
   }
   if(loop || (time = timeGetTime() - start_time,
      play_offset + time < (unsigned int)((float)GetPlayTime() / frequency)))
      return true;
   return false;
}

//----------------------------

// LS3DF 0x10057d30
void I3D_sound::SetSoundType(I3D_SOUNDTYPE type){
   if(sound_type == type)
      return;
   if(snd_src && !(voice_flags & SNDVF_3D) && type != I3DSOUND_NULL && type != I3DSOUND_AMBIENT){
      S_wave_format wf;
      snd_src->GetFormat(&wf);
      if(wf.num_channels > 1)
         dbgPrintf("WARNING ! I3D_sound::SetSoundType() - STEREO sound[%s] can be ambient only. "
            "Forcing to ambient type!",
            snd_src->GetFileName());
      else
         dbgPrintf("WARNING ! I3D_sound::SetSoundType() - Sound[%s], which isn't 3D, can be ambient only. "
            "Forcing to ambient type!",
            snd_src ? snd_src->GetFileName() : "???");
      sound_type = I3DSOUND_AMBIENT;
   }else
      sound_type = type;
   snd_flags |= SNDF_UPDATETYPE;
}

//----------------------------

// LS3DF 0x10057dd0
void I3D_sound::SetRange(float r1, float r2, float r3, float r4){
   if(IsAbsMrgZero(range_1 - r1) && IsAbsMrgZero(range_2 - r2) && IsAbsMrgZero(range_3 - r3) &&
      IsAbsMrgZero(range_4 - r4))
      return;
   range_1 = r1;
   range_2 = r2;
   range_3 = r3;
   range_4 = r4;
   snd_flags |= SNDF_UPDATERANGE;
}

//----------------------------

// LS3DF 0x10057eb0
void I3D_sound::SetCone(float in_angle, float out_angle){
   if(IsAbsMrgZero(cone_in - in_angle) && IsAbsMrgZero(cone_out - out_angle))
      return;
   cone_in = in_angle;
   cone_out = out_angle;
   if(in_angle > PI)
      cone_in = PI;
   if(out_angle > PI)
      cone_out = PI;
   snd_flags |= SNDF_UPDATECONE;
   cos_cone_in = (float)cos(cone_in * .5);
   cos_cone_out = (float)cos(cone_out * .5);
}

//----------------------------

// LS3DF 0x10057f90
void I3D_sound::SetOutVol(float vol){
   if(IsAbsMrgZero(out_vol - vol))
      return;
   out_vol = vol;
   snd_flags |= SNDF_UPDATEOUTVOL;
}

//----------------------------

// LS3DF 0x10057fd0
void I3D_sound::SetVolume(float vol){
   if(IsAbsMrgZero(volume - vol))
      return;
   volume = vol;
   snd_flags |= SNDF_UPDATEVOLUME;
}

//----------------------------

// LS3DF 0x10058010
void I3D_sound::SetLoop(bool on){
   loop = on;
   if(on)
      voice_flags |= SNDVF_LOOP;
   else
      voice_flags &= ~SNDVF_LOOP;
                              //restart the sound with the new flags
   if(frm_flags & FRMF_ON)
      SetOn(true);
}

//----------------------------

// LS3DF 0x10058060
LS3D_RESULT I3D_sound::SetCurrTime(unsigned int time){
   if(!voice)
      return I3D_OK;
   start_time = timeGetTime() - time;
   if(sound_state == SNDSTATE_3 || sound_state == SNDSTATE_4){
      pause_time = timeGetTime();
      play_offset = time;
      if(sound_state == SNDSTATE_3)
         return I3D_OK;
   }
   LS3D_RESULT ret = voice->SetCurrTime(time);
   return I3D_FAIL(ret) ? I3DERR_GENERIC : I3D_OK;
}

//----------------------------

// LS3DF 0x100580e0
void I3D_sound::SetFrequency(float freq){
   if(IsAbsMrgZero(frequency - freq))
      return;
   frequency = freq;
   snd_flags |= SNDF_UPDATEFREQ;
}

//----------------------------

// LS3DF 0x100581d0
void I3D_sound::GetRange(float &r1, float &r2, float &r3, float &r4) const{
   r1 = range_1;
   r2 = range_2;
   r3 = range_3;
   r4 = range_4;
}

//----------------------------

// LS3DF 0x10058210
void I3D_sound::GetCone(float &in_angle, float &out_angle) const{
   in_angle = cone_in;
   out_angle = cone_out;
}

//----------------------------

// LS3DF 0x10058230
unsigned int I3D_sound::GetCurrTime() const{
   if(!voice)
      return 0;
   return voice->GetCurrTime();
}

//----------------------------

// LS3DF 0x10058250
unsigned int I3D_sound::GetPlayTime() const{
   if(!voice)
      return 0;
   return snd_src->GetPlayTime();
}

//----------------------------

// LS3DF 0x10058280
void I3D_sound::SetOn(bool on, bool update){
   I3D_frame::SetOn(on);
   if(!voice)
      return;
   if(sound_type == I3DSOUND_NULL){
      voice->Stop();
      sound_state = SNDSTATE_STOPPED;
      return;
   }
   if(on){
      if(!pCurrentCamera){
         sound_state = SNDSTATE_NO_CAMERA;
         return;
      }
                              //not heard when the camera is in none of the sound's sectors, or none of its
                              // areas is active: count the time without the voice
      if(sound_sectors.size() > 0){
         I3D_sector **sct = sound_sectors.begin();
         int i;
         for(i = sound_sectors.size(); i--; ++sct){
            if(pCurrentCamera->curr_sector == *sct)
               break;
         }
         if(i < 0){
            if(sound_state == SNDSTATE_3)
               return;
            sound_state = SNDSTATE_3;
            snd_flags &= ~SNDF_PLAYING;
            pause_time = timeGetTime();
            play_offset = GetCurrTime();
            if(voice)
               voice->Stop();
            return;
         }
         snd_flags |= SNDF_IN_SECTOR;
      }
      if(sound_areas.size() > 0){
         bool in_area = false;
         I3D_area **area = sound_areas.begin();
                              //i = 0 ends the loop (LS3DF has no jump out of it)
         for(int i = sound_areas.size(); i--; ++area){
            if(CurrentActiveAreaList.exist(*area)){
               in_area = true;
               i = 0;
            }
         }
         if(!in_area){
            if(sound_state == SNDSTATE_3)
               return;
            sound_state = SNDSTATE_3;
            snd_flags &= ~SNDF_PLAYING;
            pause_time = timeGetTime();
            play_offset = GetCurrTime();
            if(voice)
               voice->Stop();
            return;
         }
         snd_flags = (snd_flags & ~SNDF_OUT_AREA) | SNDF_IN_AREA;
      }
      if(sound_state == SNDSTATE_3 || sound_state == SNDSTATE_4){
                              //continue where the counted time is now
         DWORD time = timeGetTime() - pause_time;
         unsigned int play_time = (unsigned int)((float)GetPlayTime() / frequency);
         if(!loop && play_offset + time >= play_time){
            sound_state = SNDSTATE_STOPPED;
            return;
         }
         int pos = (play_offset + time) % play_time;
         unsigned int curr_time = (unsigned int)(pos * frequency);
         SetCurrTime(curr_time);
         play_offset = curr_time;
      }else
         play_offset = 0;
      snd_flags |= SNDF_PLAYING;
      sound_state = SNDSTATE_PLAYING;
      start_time = timeGetTime();
      if(update)
         m_UpdateSound();
   }else{
      voice->Stop();
      snd_flags &= ~SNDF_PLAYING;
      sound_state = SNDSTATE_STOPPED;
   }
}

//----------------------------

                              //mock: does nothing; the real code updates the voice (volume, position, ...)
// LS3DF mock 0x10058540
void I3D_sound::m_UpdateSound(){
   OutputDebugString("void I3D_sound::m_UpdateSound()\n");
}

//----------------------------

// LS3DF 0x10059250
LS3D_RESULT I3D_sound::Duplicate(I3D_frame *const src){
   I3D_sound *snd = (I3D_sound*)src;
   if(type == snd->type){
      SetOn(false);
                              //original bug: the voice is released but not set to NULL, so Open uses the
                              // freed voice (see docs/original-bugs.md)
      if(voice)
         voice->Release();
      Open(snd->snd_src ? snd->snd_src->GetFileName() : "", snd->voice_flags, NULL, NULL);
      loop = snd->loop;
      out_vol = snd->out_vol;
      volume = snd->volume;
      frequency = snd->frequency;
      voice_flags = snd->voice_flags;
      range_1 = snd->range_1;
      range_2 = snd->range_2;
      range_3 = snd->range_3;
      range_4 = snd->range_4;
      sound_type = snd->sound_type;
      cone_in = snd->cone_in;
      cone_out = snd->cone_out;
                              //original bug: the state is the low byte of snd_flags (see
                              // docs/original-bugs.md); LS3DF inlines m_SetState here
      sound_state = (unsigned char)snd->snd_flags;
   }
   return I3D_frame::Duplicate(src);
}

//----------------------------

// LS3DF 0x10059360
void I3D_sound::m_SetState(unsigned char state){
   sound_state = state;
}

//----------------------------

                              //not 100%: register roles differ in the non-NULL path (LS3DF loads the unused
                              // temporary into edx, we use eax/ecx); the logic is the same
// LS3DF 0x10059370
const char *ISND_source::GetFileName() const{
                              //the temporary empty string is destroyed before the caller uses the pointer
                              // (harmless: the file name is never NULL)
   return file_name ? file_name : C_string("");
}

//----------------------------

// LS3DF 0x10059420
void I3D_sound::SetOn(bool on){
   SetOn(on, false);
}

//----------------------------
