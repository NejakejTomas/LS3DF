// 3D sound listener (LS3DF.dll, game 1.2). The file and folder names are guesses (folder by analogy with
// Insanity3D's ISnd2\).
// Only the decompiled methods are declared; the vtable order is not done yet.

#ifndef __IS_3DLISTENER_H
#define __IS_3DLISTENER_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"

#ifndef GHIDRA_TYPES

class ISND_3Dlistener{
   int ref;                   //+0x04
   DS3DLISTENER ds_data;      //+0x08 (name from Insanity3D)

   ISND_3Dlistener();         //private in LS3D (??0ISND_3Dlistener@@AAE@XZ)
                              //LS3D has it out of line (??1ISND_3Dlistener@@AAE@XZ), LS3DF inlines it
   ~ISND_3Dlistener(){}
   friend class ISND_driver;
public:
   virtual int I3DAPI AddRef();
   virtual int I3DAPI Release();
   virtual LS3D_RESULT I3DAPI SetPos(const S_vector &pos);
   virtual LS3D_RESULT I3DAPI SetDir(const S_vector &dir, const S_vector &up);
   virtual LS3D_RESULT I3DAPI SetVelocity(const S_vector &velocity);
   virtual LS3D_RESULT I3DAPI SetDopplerFactor(float factor);
   virtual LS3D_RESULT I3DAPI SetRolloffFactor(float factor);
   virtual LS3D_RESULT I3DAPI Update();
   virtual LS3D_RESULT I3DAPI SetEAXProperty(int index, unsigned int value);
   virtual LS3D_RESULT I3DAPI SetEAX3Property(unsigned long prop, void *data, unsigned long size);
};

#endif   //!GHIDRA_TYPES

#endif
