// Video playback interface (LS3DF.dll, game 1.2). The file name is a guess.
// Only the decompiled methods are declared; the vtable order is not done yet.
// Member names are not known; they describe what the getters return.
// GetVolume and AC3IsPlaying are inline: their code is at the end of IShow's code, in vtable order, where VC6
// puts inline virtual functions (emitted with the vtable).

#ifndef __ISHOW_H
#define __ISHOW_H

#include "LS3D.h"

struct REGION_STRUCT;

#ifndef GHIDRA_TYPES

class IShow{
   char unknown_04[0x1c];
   bool init;                 //+0x20
   char unknown_21[0x1b];
   float volume;              //+0x3c
   REGION_STRUCT *regions;    //+0x40
   char unknown_44[0x1a];
   bool unknown_5e;           //AC3IsPlaying returns !unknown_5e
public:
   virtual bool I3DAPI IsInit();
// LS3DF 0x10075820
   virtual float I3DAPI GetVolume(){ return volume; }
   virtual REGION_STRUCT *I3DAPI GetRegions();
// LS3DF 0x10075840
   virtual bool I3DAPI AC3IsPlaying(){ return !unknown_5e; }
};

#endif   //!GHIDRA_TYPES

#endif
