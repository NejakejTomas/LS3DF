// Areas (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_area.obj.
// Only partly known: just the decompiled methods, vtable order not done yet.

#ifndef __I3D_AREA_H
#define __I3D_AREA_H

#include "I3D\I3d_frame.h"

#ifndef GHIDRA_TYPES

class I3D_area: public I3D_frame{
   unsigned char unknown_140[0x178 - 0x140];
   unsigned int switch_fade_time;   //+0x178, at least 1

public:
   virtual void I3DAPI SetSwitchFadeTime(unsigned int time);
};

#endif   //!GHIDRA_TYPES

#endif
