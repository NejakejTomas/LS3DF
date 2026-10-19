// Sound frames (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_sound 0x1009ce78, 37 entries). Differences to LS3D: no AddRef and
// DebugDraw; IsPlaying takes a bool; SetVelocity takes a reference; slot 36 is new.

#ifndef __I3D_SOUND_H
#define __I3D_SOUND_H

#include "I3D\I3d_frame.h"

enum I3D_SOUNDTYPE{
};

#ifndef GHIDRA_TYPES

class I3D_sound: public I3D_frame{
protected:
   unsigned char unknown_140[0x168 - 0x140];
   float range_1;             //+0x168, SetRange/GetRange values; meaning not known
   int unknown_16c;
   float range_2;             //+0x170
   unsigned char unknown_174[0x17c - 0x174];
   float range_3;             //+0x17c
   int unknown_180;
   float range_4;             //+0x184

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
