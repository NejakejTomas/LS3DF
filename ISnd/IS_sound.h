// Sound (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Only the decompiled methods are declared; the vtable order is not done yet.

#ifndef __IS_SOUND_H
#define __IS_SOUND_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"

#ifndef GHIDRA_TYPES

class ISND_sound{
   int unknown_04;
   IDirectSoundBuffer8 *lpDSB8;  //+0x08 (name from Insanity3D)
public:
   virtual bool I3DAPI IsPlaying() const;
};

#endif   //!GHIDRA_TYPES

#endif
