// Dummy frames (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_dummy.obj.
// Virtual methods in LS3DF vtable order (I3D_dummy 0x1009b920, 21 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names.

#ifndef __I3D_DUMMY_H
#define __I3D_DUMMY_H

#include "I3D\I3d_frame.h"

                              //dmy_flags; names not known
#define DMYF_INV_MATRIX_VALID 0x00000010  //inv_matrix valid (GetWorldMatrixInv); cleared by UpdateV

#ifndef GHIDRA_TYPES

                              //size 0x19c (operator new in I3D_driver::CreateFrame)
class I3D_dummy: public I3D_frame{
   friend class I3D_driver;   //CreateFrame
   friend void __fastcall m_PrepareDummyStruct(struct DUMMY_STRUCT*, I3D_dummy*);
protected:
   I3D_bbox bbox;             //+0x140 (name from Insanity3D)
   S_matrix inv_matrix;       //+0x158, inverse of the world matrix (GetWorldMatrixInv)
   unsigned int dmy_flags;    //+0x198

private:
   I3D_dummy();

public:
//----------------------------
// Inverse of the world matrix, made when needed.
// LS3DF 0x10068840
   const S_matrix &GetWorldMatrixInv(){
      if(!(dmy_flags & DMYF_INV_MATRIX_VALID)){
         dmy_flags |= DMYF_INV_MATRIX_VALID;
         inv_matrix.Inverse(GetMatrix());
      }
      return inv_matrix;
   }

   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
//----------------------------
// Remove a weather dummy from the weather systems of all scenes.
// LS3DF 0x1001a240 I3D_dummy::`scalar deleting destructor'
   virtual ~I3D_dummy();      //LS3D: ??_GI3D_dummy@@EAEPAXI@Z
public:
   virtual void UpdateV();
private:
   virtual void LoadImage();
public:
   virtual void I3DAPI Normalize(unsigned int);
};

#endif   //!GHIDRA_TYPES

#endif
