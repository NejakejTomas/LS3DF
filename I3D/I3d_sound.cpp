#include "I3D\I3d_sound.h"
#include "ISnd\IS_3Dsound.h"
#include "ISnd\IS_source.h"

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
