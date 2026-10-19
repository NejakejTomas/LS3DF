// Dummy frames (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_dummy.obj.
// Virtual methods in LS3DF vtable order (I3D_dummy 0x1009b920, 21 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names.

#ifndef __I3D_DUMMY_H
#define __I3D_DUMMY_H

#include "I3D\I3d_frame.h"

                              //dmy_flags; names not known
#define DMYF_0010             0x00000010  //cleared when the frame changed (UpdateV)

#ifndef GHIDRA_TYPES

class I3D_dummy: public I3D_frame{
protected:
   I3D_bbox bbox;             //+0x140 (name from Insanity3D)
   unsigned char unknown_158[0x198 - 0x158];
   unsigned int dmy_flags;    //+0x198

public:
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
   virtual ~I3D_dummy();      //LS3D: ??_GI3D_dummy@@EAEPAXI@Z
public:
   virtual void UpdateV();
private:
   virtual void LoadImage();
public:
   virtual void I3DAPI Normalize(unsigned int);
};

#endif   //!GHIDRA_TYPES

#endif
