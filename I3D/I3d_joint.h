// Joint frame (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_joint.obj.
// Minimal stand-in: only what the decompiled methods use. Size and the rest of the layout not known yet.

#ifndef __I3D_JOINT_H
#define __I3D_JOINT_H

#include "I3d_frame.h"

#ifndef GHIDRA_TYPES

class I3D_joint: public I3D_frame{
   unsigned char image_data[0x44];  //+0x140; read by LoadImage (meaning not known)
   unsigned char unknown_184[0x204 - 0x184];
   int image_loaded;          //+0x204; set to 1 by LoadImage (name is a guess)
private:
   virtual void LoadImage();
};

#endif   //!GHIDRA_TYPES

#endif
