// Sound driver (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Only the members used by decompiled code are declared.

#ifndef __IS_DRIVER_H
#define __IS_DRIVER_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"

#ifndef GHIDRA_TYPES

class ISND_driver{
   char unknown_04[0x28];
   IDirectSound3DListener8 *ds_listener8;  //+0x2c, used by ISND_3Dlistener::Update
   int unknown_30;
   float volume;              //+0x34, global volume (name from Insanity3D)

   friend class ISND_3Dlistener;
   friend class ISND_sound;
public:
   virtual bool I3DAPI IsInit() const;   //not decompiled; declared so that the class has its vtable
};

#endif   //!GHIDRA_TYPES

#endif
