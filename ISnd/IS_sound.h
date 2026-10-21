// Sound (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Virtual methods in LS3DF vtable order (ISND_sound 0x1009db08, 16 entries): LS3D's order without AddRef.
// Layout from the constructor 0x1007c8e0 (size 0x1c).

#ifndef __IS_SOUND_H
#define __IS_SOUND_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"

#ifndef GHIDRA_TYPES

//----------------------------
                              //write the name of a DirectSound error to the log
void TraceDSErrors(HRESULT hr);

class ISND_source;

                              //snd_flags (meaning guessed from the code)
#define SNDF_NO_VOLUME     2  //SetVolumeLOG fails
#define SNDF_NO_PANNING    4  //SetPanning fails

class ISND_sound{
protected:
   int ref;                   //+0x04
   IDirectSoundBuffer8 *lpDSB8;  //+0x08 (name from Insanity3D)
   ISND_source *source;       //+0x0c
   unsigned int snd_flags;    //+0x10 (name from Insanity3D)
   float frequency;           //+0x14, playback frequency / frequency of the source, set by SetFrequency
                              // (name is a guess)
   float volume;              //+0x18, set by SetVolume (name is a guess)
public:
                              //inline getters (not in LS3D; names are guesses): sound management reads the
                              // members through functions (the values go through the FPU stack)
   float GetFrequency() const{ return frequency; }
   float GetVolume() const{ return volume; }
protected:
   ISND_sound();
   friend class ISND_driver;  //CreateSound
public:
   virtual int I3DAPI Release();
   virtual LS3D_RESULT I3DAPI Open(ISND_source *src, unsigned int flags);
   virtual LS3D_RESULT I3DAPI Close();
                              //overloads: VC6 puts them into the vtable in reverse order
   virtual LS3D_RESULT I3DAPI Play(ISND_source *src, unsigned int flags);
                              //priority: for sound management and DSBPLAY_TERMINATEBY_PRIORITY (new in LS3DF;
                              // LS3D's Play has only flags)
   virtual LS3D_RESULT I3DAPI Play(unsigned int flags, unsigned int priority);
   virtual LS3D_RESULT I3DAPI Stop();
   virtual unsigned int I3DAPI GetCurrTime() const;
   virtual LS3D_RESULT I3DAPI SetCurrTime(unsigned int time);
   virtual LS3D_RESULT I3DAPI SetVolume(float volume);
   virtual LS3D_RESULT I3DAPI SetVolumeLOG(float volume);
   virtual LS3D_RESULT I3DAPI SetVolumeLOG(int volume);
   virtual LS3D_RESULT I3DAPI SetFrequency(float frequency);
   virtual LS3D_RESULT I3DAPI SetPanning(float panning);
   virtual bool I3DAPI IsPlaying() const;
// LS3DF 0x1007b680
   virtual ISND_source *I3DAPI GetSource(){ return source; }
protected:
// LS3DF 0x1007c910 ISND_sound::`scalar deleting destructor'
   virtual ~ISND_sound();     //LS3D: ??_EISND_sound@@MAEPAXI@Z
};

#endif   //!GHIDRA_TYPES

#endif
