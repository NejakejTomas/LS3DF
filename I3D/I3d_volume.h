// Volumes (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_volume.obj.
// Only partly known: the vtable (I3D_volume 0x1009d158) declares only the destructor so far.

#ifndef __I3D_VOLUME_H
#define __I3D_VOLUME_H

#include "I3D\I3d_frame.h"

#ifndef GHIDRA_TYPES

                              //size 0x174 (operator new in I3D_driver::CreateFrame)
class I3D_volume: public I3D_frame{
   friend class I3D_driver;   //CreateFrame
protected:
   int unknown_140;           //+0x140 .. +0x150: meaning not known, set to 0 by the constructor
   int unknown_144;
   int unknown_148;
   int unknown_14c;
   int unknown_150;
   I3D_bbox bbox;             //+0x154 (name is a guess)
   int unknown_16c;           //+0x16c, meaning not known
   int unknown_170;           //+0x170, meaning not known

private:
   I3D_volume();
   virtual ~I3D_volume();     //LS3D: ??_GI3D_volume@@EAEPAXI@Z
};

#endif   //!GHIDRA_TYPES

#endif
