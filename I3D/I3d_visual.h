// Visual frames (LS3DF.dll, game 1.2). The file name is a guess.
// I3D_visual has two bases: I3D_frame at +0 and I3D_void_interface at +0x140 (~I3D_visual 0x1005a370 sets both
// vtable pointers). Virtual methods in LS3DF vtable order (I3D_visual frame part 0x1009d098, 28 entries: LS3D's
// order without AddRef and DebugDraw; I3D_void_interface part 0x1009d088, 4 entries).

#ifndef __I3D_VISUAL_H
#define __I3D_VISUAL_H

#include "I3D\I3d_frame.h"

                              //vis_flags; names not known
#define VISF_0004             0x00000004  //meaning not known; set when a particle element's transparency or
                                          // color changes (I3D_part_element::Tick)
#define VISF_0040             0x00000040  //mesh vertices are in world space (I3D_object::SetSpace)
#define VISF_LIGHT_AVERAGE    0x00000080  //LightingProcess gives all vertices their average color (name is a guess)
#define VISF_20000            0x00020000  //bound_volume valid (else UpdateBoundProc makes it; SetJointsChanged
                                          // clears it)
#define VISF_1000             0x00001000  //meaning not known; TCF_SKIP_VISF_1000 skips such visuals
#define VISF_40000            0x00040000  //world bound volume valid (UpdateWBoundProc)
#define VISF_ZBIAS            0x00000100  //drawn with z-bias 2 (Render; names are guesses)
#define VISF_NO_FOG           0x00008000  //drawn without fog
#define VISF_1C0000           0x001c0000
#define VISF_0800             0x00000800  //meaning not known; set by I3D_object's constructor
#define VISF_SHADOW_1         0x00000200  //shadow mode 1 or 2
#define VISF_SHADOW_2         0x00000400  //shadow mode 2
#define VISF_PROJECTOR_1      0x00002000  //projector mode 1 or 2
#define VISF_PROJECTOR_2      0x00004000  //projector mode 2
#define VISF_0010             0x00000010  //meaning not known; ProcessProjector
#define VISF_0020             0x00000020  //meaning not known; FindVisualsR skips such visuals
#define VISF_MIRROR_COPY      0x00010000  //a mirrored copy made by I3D_mirror::ProcessMirror (name is a guess)
#define VISF_DUPLICATE_MASK   0x0002ffd0  //flags copied by Duplicate (name is a guess)
#define VISF_INV_MATRIX_VALID 0x00100000  //inv_geo_matrix valid (GetInvGeoMatrix)
                              //I3D_object: the first UV set of the current level of detail must be copied
                              // again (GetObjectLOD changed the level whose UVs are used)
#define VISF_LOD_UV_CHANGED   0x02000000

                              //meaning of the modes not known
enum SHADOW_MODE{
   SHADOW_MODE_0,
   SHADOW_MODE_1,
   SHADOW_MODE_2
};

struct RENDER_FG_HELP_STRUCT;

#ifndef GHIDRA_TYPES

                              //default (empty) morph interface
class I3D_void_interface{
public:
   virtual int I3DAPI NumLevels() const;
   virtual int I3DAPI NumRegions() const;
   virtual LS3D_RESULT I3DAPI SetWeight(int, int, float);
   virtual float I3DAPI GetWeight(int, int) const;
};

//----------------------------

class I3D_visual: public I3D_frame, public I3D_void_interface{
   friend void __fastcall TestColGeoFrame(I3D_frame*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFrame(I3D_frame*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFaces(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend class I3D_frame;    //UpdateChildren
   friend class I3D_scene;    //TestColSphereVisual: flags
   friend class I3D_emitor;   //Duplicate reads visual_type
   friend class I3D_lit_object;  //Duplicate calls UpdateWBoundProc of the source
   friend class I3D_land_patch;  //m_Tessellate calls UpdateWBoundProc
   friend void __fastcall FindVisualsR(I3D_frame*);   //reads vis_flags
   friend class I3D_mirror;   //ProcessMirror makes the mirrored copies
   friend void __fastcall FindReceiversR(I3D_frame*); //I3D_projector::MakeProjection
   friend class I3D_projector;   //ProcessProjector, ProcessRecList: the receivers' flags and bound volumes
   friend class ShadowVisual;    //ProcessShadow: the same as I3D_projector
   friend class I3D_billboard;   //Duplicate calls UpdateWBoundProc of the source
   friend class I3D_object;   //Duplicate calls UpdateWBoundProc of the source
   friend class I3D_lensflare;   //Duplicate calls UpdateWBoundProc of the source
   friend class I3D_part_element_base;   //m_AddFGroups calls UpdateWBoundProc
   friend class I3D_singlemesh;  //Duplicate calls UpdateWBoundProc of the source
   friend class I3D_singlemorph; //Duplicate calls UpdateWBoundProc of the source
   friend class I3D_morph;    //Duplicate calls UpdateWBoundProc of the source
   friend LS3D_RESULT LoadImage(const char*, const _FILETIME*);   //reads vis_flags
   friend void __fastcall CTP_EnumProcFirst(I3D_frame*);   //sets view_depth
   friend void __fastcall objEnumProc(I3D_frame*);   //reads the type and view_depth
   friend class I3D_driver;   //Render: flags, world bound volume
   friend bool __fastcall LightingProcess(void*, unsigned int, class I3D_mesh_level*, void*, unsigned int,
      class I3D_object*, const struct S_matrix&, unsigned int, bool, class lod*);   //flags, world bound volume
   friend LS3D_RESULT __fastcall duplicateChildren(I3D_frame*, I3D_frame*);   //reads visual_type
   friend void __fastcall SetSpaceR(I3D_frame*);   //I3D_scene::SetSpace: reads visual_type
protected:
   S_matrix inv_geo_matrix;   //+0x144, inverse of the world matrix (GetInvGeoMatrix; name is a guess)
   I3D_bvolume bound_volume_w;   //+0x184, world bound volume (GetBoundVolW; name is ours)
   I3D_bvolume bound_volume;  //+0x1ac, SetBoundVolume (name is a guess)
   int visual_type;
   unsigned int vis_flags;    //+0x1d8
                              //+0x1dc, (distance from the camera's view plane + 10000) * 1000, set by the portal
                              // culling (CTP_EnumProcFirst; name is a guess)
   float view_depth;

public:
                              //name from Insanity3D's GetVisualType1; a reference: Renderer.exe's copy 0x47ad70
   const int &GetVisualType() const{ return visual_type; }
   unsigned int GetVisFlags() const{ return vis_flags; }   //Insanity3D name
                              //names ours
   void SetVisFlags(unsigned int flags){ vis_flags |= flags; }
   void ClearVisFlags(unsigned int flags){ vis_flags &= ~flags; }

//----------------------------
// Clear VISF_40000 (name is ours). The test is a guess: LS3DF has no test, but only a branch here gives its code
// (VC6 removes the test, the branch keeps the load and the store of vis_flags apart; docs/codegen.md).
   void ResetWBound(){
      if(vis_flags & VISF_40000)
         vis_flags &= ~VISF_40000;
      else
         vis_flags &= ~VISF_40000;
   }

//----------------------------
// World matrix of the geometry (identity for VISF_0040).
// LS3DF 0x1002ad00
   const S_matrix &GetGeoMatrix(){
      if(vis_flags & VISF_0040)
         return *(S_matrix*)I3D_identity_matrix;
      if(!(frm_flags & FRMF_WMAT_VALID))
         UpdateWMatrixProc();
      return matrix;
   }

//----------------------------
// Inverse of GetGeoMatrix, made when needed (name is a guess).
   const S_matrix &GetInvGeoMatrix(){
      if(vis_flags & VISF_0040)
         return *(S_matrix*)I3D_identity_matrix;
      if(!(vis_flags & VISF_INV_MATRIX_VALID)){
         vis_flags |= VISF_INV_MATRIX_VALID;
         inv_geo_matrix.Inverse(GetMatrix());
      }
      return inv_geo_matrix;
   }

//----------------------------
// Set the bounding volume; also clears VISF_40000 unless VISF_0040 is set.
   void SetBoundVolume(const I3D_bvolume &bvol);

//----------------------------
// Bounding volume in local space, made first if not valid.
   const I3D_bvolume &GetBoundVolume(){
      if(!(vis_flags & VISF_20000))
         UpdateBoundProc();
      return bound_volume;
   }

//----------------------------
// Bounding volume in world space, made first if not valid (name ours: LS3D has no out-of-line copy).
   const I3D_bvolume &GetBoundVolW(){
      if(!(vis_flags & VISF_40000))
         UpdateWBoundProc();
      return bound_volume_w;
   }

protected:
   I3D_visual();

// LS3DF 0x1005a350 I3D_visual::`scalar deleting destructor'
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

//----------------------------
// Compute the world bound volume (bound_volume_w) from bound_volume and the world matrix.
   I3D_EXPORT void I3DAPI UpdateWBoundProc(); //LS3D: ?UpdateWBoundProc@I3D_visual@@AAGXXZ
public:
//----------------------------
// Add the visual's face groups to the render list; the base adds nothing (e.g. I3D_mirror).
                              //LS3D has both as inline COMDATs; LS3DF folds them with other empty functions
// LS3DF 0x10088970
   virtual void m_AddFGroups(){}

//----------------------------
// Render one face group added by m_AddFGroups; the base does nothing.
// LS3DF 0x1004e970
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT*){}
};

#endif   //!GHIDRA_TYPES

#endif
