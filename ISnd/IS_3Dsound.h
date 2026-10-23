// 3D sound (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Virtual methods in LS3DF vtable order (ISND_3Dsound 0x1009d9e0, 23 entries): LS3D's order without AddRef.
// Layout from the constructor 0x1007b370 (size 0x24).

#ifndef __IS_3DSOUND_H
#define __IS_3DSOUND_H

#include "ISnd\IS_sound.h"

#ifndef GHIDRA_TYPES

class ISND_3Dsound: public ISND_sound{
   friend class I3D_sound;    //m_UpdateSound sets the 3D mode of lpDSB3D8
   bool is_3d_init;           //+0x1c, returned by Is3DInit (name is a guess)
   IDirectSound3DBuffer8 *lpDSB3D8; //+0x20 (name from Insanity3D)
public:
   ISND_3Dsound();
   virtual LS3D_RESULT I3DAPI Open(ISND_source *src, unsigned int flags);
   virtual LS3D_RESULT I3DAPI Close();
private:
// LS3DF 0x1007b390 ISND_3Dsound::`scalar deleting destructor'
   virtual ~ISND_3Dsound();   //LS3D: ??_EISND_3Dsound@@EAEPAXI@Z
public:
   virtual bool I3DAPI Is3DInit() const;
   virtual LS3D_RESULT I3DAPI SetPos(const S_vector &pos);
   virtual LS3D_RESULT I3DAPI SetDir(const S_vector &dir);
   virtual LS3D_RESULT I3DAPI SetVelocity(const S_vector &velocity);
   virtual LS3D_RESULT I3DAPI SetDistances(float min, float max);
   virtual LS3D_RESULT I3DAPI SetCone(float in_angle, float out_angle);
   virtual LS3D_RESULT I3DAPI SetOutVolume(float out_vol);
};

#endif   //!GHIDRA_TYPES

#endif
