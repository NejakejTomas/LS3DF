// Particle emitors and their elements (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_particle.obj.
// I3D_emitor: virtual methods in LS3DF vtable order (0x1009c538, 27 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names.
// I3D_part_element_base: only the decompiled methods are declared (the I3D_object stand-in declares no
// virtual methods, so the slots are not right yet).

#ifndef __I3D_PARTICLE_H
#define __I3D_PARTICLE_H

#include "I3D\I3d_frame.h"
#include "I3D\I3d_object.h"
#include "C_list.h"

#ifndef GHIDRA_TYPES
                              //empty enums are not valid C (Ghidra parser)
enum PARTICLE_PARAM{
};
#endif

#ifndef GHIDRA_TYPES

class I3D_sector;
class I3D_mesh_object;

                              //one particle (element) of an emitor
class I3D_part_element_base: public I3D_object{
protected:
   unsigned char unknown_21c[0x280 - 0x21c];
   I3D_sector *sector;        //+0x280

public:
   virtual void I3DAPI SetSector(I3D_sector *sct);
};

//----------------------------

class I3D_emitor: public I3D_frame{
protected:
   unsigned char unknown_140[0x14c - 0x140];
   C_list<I3D_part_element_base*> elements;  //+0x14c (name is a guess)
   unsigned char unknown_15c[0x168 - 0x15c];
   int unknown_168;           //cleared when the frame changed (UpdateV); meaning not known

public:
   virtual void I3DAPI Tick(int time);
   virtual void I3DAPI SetOn(bool on);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
   virtual ~I3D_emitor();     //LS3D: ??_GI3D_emitor@@EAEPAXI@Z
public:
   virtual void UpdateV();
private:
   virtual void LoadImage();
public:
   virtual void I3DAPI SetMesh(I3D_mesh_object *const mesh);
   virtual LS3D_RESULT I3DAPI SetParam(PARTICLE_PARAM param, unsigned int value);
   virtual unsigned int I3DAPI GetParam(PARTICLE_PARAM param);
   virtual void I3DAPI Reset();
   virtual void I3DAPI KillElements();
   virtual void I3DAPI TickElements(int time);
   virtual void I3DAPI SetOnElements(bool on);
};

#endif   //!GHIDRA_TYPES

#endif
