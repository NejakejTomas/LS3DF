// 3D sound listener (LS3DF.dll, game 1.2). The file and folder names are guesses (folder by analogy with
// Insanity3D's ISnd2\).
// Virtual methods in LS3DF vtable order (0x1009d968, 13 entries): LS3D's order, but Update comes after
// GetEAX3Property, and there is one more method at the end.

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
   ~ISND_3Dlistener();        //private in LS3D (??1ISND_3Dlistener@@AAE@XZ)
   friend class ISND_driver;
   friend class I3D_scene;    //the destructor deletes the listener
public:
   virtual int I3DAPI AddRef();
   virtual int I3DAPI Release();
   virtual LS3D_RESULT I3DAPI SetPos(const S_vector &pos);
   virtual LS3D_RESULT I3DAPI SetDir(const S_vector &dir, const S_vector &up);
   virtual LS3D_RESULT I3DAPI SetVelocity(const S_vector &velocity);
   virtual LS3D_RESULT I3DAPI SetDistanceFactor(float factor);
   virtual LS3D_RESULT I3DAPI SetDopplerFactor(float factor);
   virtual LS3D_RESULT I3DAPI SetRolloffFactor(float factor);
   virtual LS3D_RESULT I3DAPI SetEAXProperty(int index, unsigned int value);
   virtual LS3D_RESULT I3DAPI SetEAX3Property(unsigned long prop, void *data, unsigned long size);
   virtual LS3D_RESULT I3DAPI GetEAX3Property(unsigned long prop, void *data, unsigned long size,
      unsigned long *ret_size);
//----------------------------
// Send the listener data to DirectSound (applied at once).
   virtual LS3D_RESULT I3DAPI Update();
//----------------------------
// Apply the deferred DirectSound 3D settings; not in LS3D (name is a guess, from the DirectSound method).
   virtual LS3D_RESULT I3DAPI CommitDeferredSettings();
};

#endif   //!GHIDRA_TYPES

#endif
