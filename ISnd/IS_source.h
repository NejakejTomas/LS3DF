// Sound source (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Only the decompiled methods are declared; the vtable order is not done yet.

#ifndef __IS_SOURCE_H
#define __IS_SOURCE_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"

                              //field names from Insanity3D
struct S_wave_format{
   unsigned int num_channels;
   unsigned int bytes_per_sample;
   unsigned int samples_per_sec;
   unsigned int size;         //size of data, in bytes
};

#ifndef GHIDRA_TYPES

class ISND_source{
   char unknown_04[0xc];
   S_wave_format wf;          //+0x10
   IDirectSoundBuffer8 *lpDSB8;  //+0x20 (name from Insanity3D)
   float bytes_per_msec;      //+0x24, divides byte counts to get milliseconds (name is a guess)
   void *save_lock_ptr1;      //+0x28 (names from Insanity3D)
   int unknown_2c;
   DWORD save_lock_size1;     //+0x30

   friend class ISND_sound;
public:
   virtual bool I3DAPI IsOpen() const;
   virtual unsigned int I3DAPI GetPlayTime() const;
   virtual LS3D_RESULT I3DAPI GetFormat(S_wave_format *format);
   virtual LS3D_RESULT I3DAPI Lock(void **area);
   virtual LS3D_RESULT I3DAPI Unlock();
};

#endif   //!GHIDRA_TYPES

#endif
