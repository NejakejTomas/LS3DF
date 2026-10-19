// Lights (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_light 0x1009bc88, 27 entries): LS3D's order without AddRef and
// DebugDraw. VC6 puts overloaded virtual functions into the vtable in reverse declaration order (SetColor).

#ifndef __I3D_LIGHT_H
#define __I3D_LIGHT_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

enum I3D_LIGHTTYPE{
};

class I3D_sector;

#ifndef GHIDRA_TYPES

class I3D_light: public I3D_frame{
protected:
   C_list<I3D_sector*> light_sectors;  //+0x140, sectors the light is in (name from Insanity3D)
   unsigned int mode;         //+0x150
   int unknown_154;
   float power;               //+0x158
   S_vector color;            //+0x15c
   unsigned char unknown_168[0x190 - 0x168];
   S_vector scaled_color;     //+0x190, color * power

public:
   virtual void I3DAPI SetOn(bool on);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
   virtual ~I3D_light();      //LS3D: ??_GI3D_light@@EAEPAXI@Z
   virtual void UpdateV();
   virtual void SaveImage();
   virtual void LoadImage();
public:
   virtual void I3DAPI SetLightType(I3D_LIGHTTYPE);
   virtual void I3DAPI SetColor(const S_vector &color);
   virtual void I3DAPI SetColor(float r, float g, float b);
   virtual void I3DAPI SetPower(float power);
   virtual void I3DAPI SetMode(unsigned int mode);
   virtual void I3DAPI SetRange(float r_near, float r_far);
   virtual void I3DAPI SetCone(float inner, float outer);
};

#endif   //!GHIDRA_TYPES

#endif
