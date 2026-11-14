// Volumes (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_volume.obj.
// Only partly known. Vtable I3D_volume 0x1009d158: I3D_frame's entries, then GetVolumeType.

#ifndef __I3D_VOLUME_H
#define __I3D_VOLUME_H

#include "I3D\I3d_frame.h"

                              //volume types (names from Insanity3D)
enum I3D_VOLUMETYPE{
   I3DVOLUME_NULL,
   I3DVOLUME_SPHERE,
   I3DVOLUME_RECTANGLE,
   I3DVOLUME_BOX,
   I3DVOLUME_CYLINDER,
   I3DVOLUME_CAPCYL,
   I3DVOLUME_6                //not in Insanity3D; name not known
};

#ifndef GHIDRA_TYPES

                              //size 0x174 (operator new in I3D_driver::CreateFrame)
class I3D_volume: public I3D_frame{
   friend class I3D_driver;   //CreateFrame
protected:
   I3D_VOLUMETYPE volume_type;//+0x140 (name from Insanity3D)
   int unknown_144;           //+0x144 .. +0x150: meaning not known, set to 0 by the constructor
   int unknown_148;
   int unknown_14c;
   int unknown_150;
   I3D_bbox bbox;             //+0x154 (name is a guess)
   int unknown_16c;           //+0x16c, meaning not known
   int unknown_170;           //+0x170, meaning not known

private:
   I3D_volume();
// LS3DF 0x1005a820 I3D_volume::`scalar deleting destructor'
   virtual ~I3D_volume();     //LS3D: ??_GI3D_volume@@EAEPAXI@Z
public:
//----------------------------
// Update the local and world matrix; first fixes the scale the volume type allows (after a change).
   virtual void UpdateV();

//----------------------------
// Type of the volume.
   virtual I3D_VOLUMETYPE I3DAPI GetVolumeType() const;

//----------------------------
// If 'name' starts with "vol", give it to 'dummy' and return the dummy as a volume; otherwise NULL.
// Not called in LS3D nor LS3DF (the linker drops it), but its strnicmp reference keeps strnicmp.obj and an
// OLDNAMES alias object in LS3DF (docs/toolchain.md, "A dropped function still pulls its CRT objects").
   static I3D_volume *CreateAutoVolume(class I3D_dummy *dummy, char *name);
};

#endif   //!GHIDRA_TYPES

#endif
