// Portals between sectors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_portal.obj.
// Only partly known. LS3DF vtable (0x1009c738, 2 entries): SetOn, IsOn (LS3D also had DebugDraw).

#ifndef __I3D_PORTAL_H
#define __I3D_PORTAL_H

#include "I3D\I3d_frame.h"

                              //prt_flags
#define PRTF_ON               0x00000004

#ifndef GHIDRA_TYPES

class I3D_portal{
   int num_vertices;          //+0x04
   unsigned int prt_flags;    //+0x08; LoadImage reads it and the 0x1c + num_vertices * 12 bytes after it
   unsigned char unknown_0c[0xfc - 0x0c];
   I3D_portal *connect_portal;//+0xfc, portal we are connected to (name from Insanity3D)

public:
//----------------------------
// Load the portal's state from the image file (LoadImageHandle).
   void LoadImage();

//----------------------------
// Switch the portal and its connected portal on or off.
   virtual void I3DAPI SetOn(bool on);

//----------------------------
   virtual bool I3DAPI IsOn() const;
};

#endif   //!GHIDRA_TYPES

#endif
