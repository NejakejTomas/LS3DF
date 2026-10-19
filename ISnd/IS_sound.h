// Sound (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Only the decompiled methods are declared; the vtable order is not done yet.

#ifndef __IS_SOUND_H
#define __IS_SOUND_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"

#ifndef GHIDRA_TYPES

                              //snd_flags (meaning guessed from the code)
#define SNDF_NO_VOLUME     2  //SetVolumeLOG fails
#define SNDF_NO_PANNING    4  //SetPanning fails

class ISND_sound{
   int unknown_04;
protected:
   IDirectSoundBuffer8 *lpDSB8;  //+0x08 (name from Insanity3D)
   class ISND_source *source; //+0x0c
   unsigned int snd_flags;    //+0x10 (name from Insanity3D)
   char unknown_14[0xc];
public:
   virtual unsigned int I3DAPI GetCurrTime() const;
   virtual LS3D_RESULT I3DAPI SetVolumeLOG(int volume);
   virtual LS3D_RESULT I3DAPI SetPanning(float panning);
   virtual bool I3DAPI IsPlaying() const;
};

#endif   //!GHIDRA_TYPES

#endif
