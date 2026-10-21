// Sound source (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Virtual methods in LS3DF vtable order (ISND_source 0x1009db90, 8 entries): LS3D's order without AddRef.

#ifndef __IS_SOURCE_H
#define __IS_SOURCE_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"
#include "C_string.h"
#include <string.h>

                              //field names from Insanity3D
struct S_wave_format{
   unsigned int num_channels;
   unsigned int bytes_per_sample;
   unsigned int samples_per_sec;
   unsigned int size;         //size of data, in bytes
#ifndef GHIDRA_TYPES
   inline void Clear(){ memset(this, 0, sizeof(S_wave_format)); }
#endif
};

#ifndef GHIDRA_TYPES

class ISND_source{
   int ref;                   //+0x04
   unsigned int open_flags;   //+0x08, flags of the open sound (I3D_sound::Open uses them for the voice; name
                              // is a guess)
   C_string file_name;        //+0x0c (LS3D: GetFileName)
   S_wave_format wf;          //+0x10
   IDirectSoundBuffer8 *lpDSB8;  //+0x20 (name from Insanity3D)
   float bytes_per_msec;      //+0x24, divides byte counts to get milliseconds (name is a guess)
   void *save_lock_ptr1;      //+0x28 (names from Insanity3D)
   int unknown_2c;
   DWORD save_lock_size1;     //+0x30
   int unknown_34;
   WAVEFORMATEX wave_format;  //+0x38, format of lpDSB8, from the file's "fmt " chunk (name is a guess)

   ISND_source();
   ~ISND_source();

   friend class ISND_driver;  //CreateSource
   friend class ISND_sound;
   friend class I3D_sound;    //Open shares sources (ref, open_flags)
public:
//----------------------------
// Name of the open file. Defined in I3d_sound.cpp (as in LS3D).
   const char *GetFileName() const;

   virtual int I3DAPI Release();
   virtual LS3D_RESULT I3DAPI Open(const char *fname, unsigned int flags);
   virtual void I3DAPI Close();
   virtual bool I3DAPI IsOpen() const;
   virtual unsigned int I3DAPI GetPlayTime() const;
   virtual LS3D_RESULT I3DAPI GetFormat(S_wave_format *format);
   virtual LS3D_RESULT I3DAPI Lock(void **area);
   virtual LS3D_RESULT I3DAPI Unlock();
};

#endif   //!GHIDRA_TYPES

#endif
