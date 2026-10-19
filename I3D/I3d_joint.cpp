#include "I3d_joint.h"

                              //from rw_data.dll and the loader (not decompiled yet)
extern "C" int __stdcall dtaRead(int handle, void *buf, int len);
extern int LoadImageHandle;

//----------------------------

// LS3DF 0x1001ef10
void I3D_joint::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, image_data, sizeof(image_data));
   image_loaded = 1;
}
