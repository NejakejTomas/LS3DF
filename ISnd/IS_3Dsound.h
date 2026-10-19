// 3D sound (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Only the decompiled methods are declared; the vtable order is not done yet.

#ifndef __IS_3DSOUND_H
#define __IS_3DSOUND_H

#include "ISnd\IS_sound.h"

#ifndef GHIDRA_TYPES

class ISND_3Dsound: public ISND_sound{
   IDirectSound3DBuffer8 *lpDSB3D8; //+0x20 (name from Insanity3D)
public:
   virtual LS3D_RESULT I3DAPI SetDistances(float min, float max);
   virtual LS3D_RESULT I3DAPI SetCone(float in_angle, float out_angle);
   virtual LS3D_RESULT I3DAPI SetOutVolume(float out_vol);
};

#endif   //!GHIDRA_TYPES

#endif
