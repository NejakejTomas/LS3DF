#include "I3D\I3d_sound.h"
#include "ISnd\IS_3Dsound.h"
#include "ISnd\IS_source.h"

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
