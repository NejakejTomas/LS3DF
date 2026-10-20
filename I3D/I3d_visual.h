// Visual frames (LS3DF.dll, game 1.2). The file name is a guess.
// I3D_visual has two bases: I3D_frame at +0 and I3D_void_interface at +0x140 (~I3D_visual 0x1005a370 sets both
// vtable pointers). Virtual methods in LS3DF vtable order (I3D_visual frame part 0x1009d098, 28 entries: LS3D's
// order without AddRef and DebugDraw; I3D_void_interface part 0x1009d088, 4 entries).

#ifndef __I3D_VISUAL_H
#define __I3D_VISUAL_H

#include "I3D\I3d_frame.h"

                              //vis_flags; names not known
#define VISF_0040             0x00000040
#define VISF_20000            0x00020000  //meaning not known (I3D_singlemesh::SetJointsChanged clears it)
#define VISF_40000            0x00040000
#define VISF_1C0000           0x001c0000

#ifndef GHIDRA_TYPES
                              //empty enums are not valid C (Ghidra parser)
enum SHADOW_MODE{
};
#endif

struct RENDER_FG_HELP_STRUCT;

#ifndef GHIDRA_TYPES

                              //default (empty) morph interface
class I3D_void_interface{
public:
// LS3DF 0x10087520
   virtual int I3DAPI NumLevels() const{ return 0; }
// LS3DF 0x10087520
   virtual int I3DAPI NumRegions() const{ return 0; }
// LS3DF 0x1005a760
   virtual LS3D_RESULT I3DAPI SetWeight(int, int, float){ return I3DERR_GENERIC; }
// LS3DF 0x1005a770
   virtual float I3DAPI GetWeight(int, int) const{ return 0.0f; }
};

//----------------------------

class I3D_visual: public I3D_frame, public I3D_void_interface{
   friend class I3D_frame;    //UpdateChildren
protected:
   S_matrix unknown_144;      //+0x144, identity after construction; meaning not known
   I3D_bvolume unknown_184;   //+0x184, meaning not known (maybe the hierarchy bound volume)
   I3D_bvolume bound_volume;  //+0x1ac, SetBoundVolume (name is a guess)
   int unknown_1d4;
   unsigned int vis_flags;    //+0x1d8

public:
//----------------------------
// World matrix of the geometry (identity for VISF_0040).
// LS3DF 0x1002ad00
   const S_matrix &GetGeoMatrix(){
      if(vis_flags & VISF_0040)
         return identity_matrix;
      if(!(frm_flags & FRMF_WMAT_VALID))
         UpdateWMatrixProc();
      return matrix;
   }

//----------------------------
// Set the bounding volume; also clears VISF_40000 unless VISF_0040 is set.
   void SetBoundVolume(const I3D_bvolume &bvol);

protected:
   I3D_visual();

   virtual ~I3D_visual();     //LS3D: ??_GI3D_visual@@MAEPAXI@Z
private:
   virtual void UpdateV();
public:
   virtual void I3DAPI SetSpace(bool);
   virtual void I3DAPI SetShadowMode(SHADOW_MODE);
   virtual SHADOW_MODE I3DAPI GetShadowMode() const;
   virtual void I3DAPI SetProjectorMode(SHADOW_MODE);
   virtual SHADOW_MODE I3DAPI GetProjectorMode() const;
private:
   virtual void I3DAPI UpdateBoundProc();
public:
   virtual void m_AddFGroups();
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT*);
};

#endif   //!GHIDRA_TYPES

#endif
