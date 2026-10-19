// Sound frames (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_sound 0x1009ce78, 37 entries). Differences to LS3D: no AddRef and
// DebugDraw; IsPlaying takes a bool; SetVelocity takes a reference; slot 36 is new.

#ifndef __I3D_SOUND_H
#define __I3D_SOUND_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

#ifndef GHIDRA_TYPES

                              //empty enums are not valid C (Ghidra parser)
enum I3D_SOUNDTYPE{
};

class ISND_3Dsound;
class ISND_source;
class I3D_sector;
class I3D_area;

                              //snd_flags; names from Insanity3D (other values there), meaning from the code
#define SNDF_UPDATERANGE   4  //name is a guess; set by SetRange
#define SNDF_UPDATECONE    0x40

class I3D_sound: public I3D_frame{
   friend class I3D_sector;   //DeleteSound changes sound_sectors
   friend class I3D_area;     //DeleteSound changes sound_areas
protected:
   unsigned int snd_flags;    //+0x140, SNDF_* (member names from Insanity3D)
   unsigned char unknown_144[0x15c - 0x144];
   ISND_3Dsound *voice;       //+0x15c, NULL if no voice
   ISND_source *snd_src;      //+0x160
   int unknown_164;
   float range_1;             //+0x168, SetRange/GetRange values; meaning not known
   int unknown_16c;
   float range_2;             //+0x170
   unsigned char unknown_174[0x17c - 0x174];
   float range_3;             //+0x17c
   int unknown_180;
   float range_4;             //+0x184
   unsigned char unknown_188[0x1a0 - 0x188];
   float cone_in;             //+0x1a0
   float cos_cone_in;         //+0x1a4, cos(cone_in / 2)
   float cone_out;            //+0x1a8
   float cos_cone_out;        //+0x1ac, cos(cone_out / 2)
   unsigned char unknown_1b0[0x1cc - 0x1b0];
   C_list<I3D_sector*> sound_sectors;  //+0x1cc, sectors the sound is in (name from Insanity3D)
   C_list<I3D_area*> sound_areas;      //+0x1dc, areas the sound is in (name is a guess)

public:
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
   virtual ~I3D_sound();      //LS3D: ??_GI3D_sound@@EAEPAXI@Z
   virtual void SaveImage();
   virtual void LoadImage();
public:
   virtual LS3D_RESULT I3DAPI Open(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb_proc,
      void *cb_context);
   virtual bool I3DAPI IsPlaying(bool) const;   //LS3DF slot 21 (0x10057c40); name and const from LS3D
   virtual void I3DAPI SetSoundType(I3D_SOUNDTYPE);
   virtual void I3DAPI SetRange(float, float, float, float);
   virtual void I3DAPI SetCone(float, float);
   virtual void I3DAPI SetOutVol(float);
   virtual void I3DAPI SetVolume(float);
   virtual void I3DAPI SetLoop(bool);
   virtual LS3D_RESULT I3DAPI SetCurrTime(unsigned int);
   virtual void I3DAPI SetFrequency(float);
   virtual void I3DAPI GetRange(float&, float&, float&, float&) const;
   virtual void I3DAPI GetCone(float&, float&) const;
   virtual unsigned int I3DAPI GetCurrTime() const;
   virtual unsigned int I3DAPI GetPlayTime() const;
                              //SetOn(bool) overrides I3D_frame's slot; declared here because VC6 puts the new
                              //SetOn(bool, bool) where the first SetOn of the class is declared
   virtual void I3DAPI SetOn(bool on);
   virtual void I3DAPI SetOn(bool on, bool);
   virtual void I3DAPI SetVelocity(const S_vector&);
   virtual void I3DAPI unknown_vfunc_36();     //LS3DF 0x10058530; name not known
};

#endif   //!GHIDRA_TYPES

#endif
