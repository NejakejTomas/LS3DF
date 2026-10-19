// Sound source (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Only the decompiled methods are declared; the vtable order is not done yet.

#ifndef __IS_SOURCE_H
#define __IS_SOURCE_H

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
public:
   virtual bool I3DAPI IsOpen() const;
   virtual LS3D_RESULT I3DAPI GetFormat(S_wave_format *format);
};

#endif   //!GHIDRA_TYPES

#endif
