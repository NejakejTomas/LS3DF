// User frames (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_user.obj.
// Virtual methods in LS3DF vtable order (I3D_user 0x1009cff8, 20 entries): only Duplicate and the destructor
// are overridden.

#ifndef __I3D_USER_H
#define __I3D_USER_H

#include "I3D\I3d_frame.h"

#ifndef GHIDRA_TYPES

                              //size 0x144 (operator new in I3D_driver::CreateFrame)
class I3D_user: public I3D_frame{
   friend class I3D_driver;   //CreateFrame
protected:
   unsigned int add_data;     //+0x140, user data (name from Insanity3D)

private:
   I3D_user();
public:
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
// LS3DF 0x1005a170 I3D_user::`scalar deleting destructor'
   virtual ~I3D_user();       //LS3D: ??_GI3D_user@@EAEPAXI@Z
};

#endif   //!GHIDRA_TYPES

#endif
