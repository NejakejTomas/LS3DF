// Materials (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_material 0x1009bea0, 19 entries; LS3D's AddRef is gone). VC6 puts
// overloaded virtual functions into the vtable in reverse declaration order (SetEnvTexture).
// Member names from Insanity3D (Material.h) where it has them; flag names are not known.
// Inline methods: their code is at the end of I3d_material's code, in vtable order (IsCkey, IsAnim; the empty
// UpdateTexture/UpdateEnvTexture are folded with other empty functions in LS3DF).

#ifndef __I3D_MATERIAL_H
#define __I3D_MATERIAL_H

#include <windows.h>
#include "LS3D.h"
#include <vector>                     //after LS3D.h: LS3DF's I3d_material has its zero_vec initializer before the
                                      // std::vector copies
#include "IGraph\ITexture.h"

                              //mat_flags; bits 0-7 env tile, 8-10 env type, 12-14 env mode
#define MATF_ENV_TILE_MASK 0x000000ff
#define MATF_ENV_TYPE_MASK 0x00000700
#define MATF_ENV_MODE_MASK 0x00007000
#define MATF_ENV_TYPE_SHIFT 8
#define MATF_00000800      0x00000800  //meaning not known; I3D_object::m_RenderFGroup draws level of detail 0
#define MATF_CLAMP_U       0x00010000  //texture addressing U clamped, not wrapped (name is a guess)
#define MATF_CLAMP_V       0x00020000  //texture addressing V clamped (name is a guess)
#define MATF_TEXTURE       0x00040000
#define MATF_ENV_TEXTURE   0x00080000
#define MATF_ANIM          0x04000000
                              //texture creation (GetCreateFlags; names are ours, from the ITC_ flag each one sets)
#define MATF_KEEP_PIXELS   0x00008000  //ITC_KEEP_PIXELS
#define MATF_TRUECOLOR     0x00100000  //ITC_TRUECOLOR
#define MATF_NO_DXT        0x00200000  //no ITC_DXT
#define MATF_NO_HALF_SIZE  0x00400000  //no ITC_HALF_SIZE
#define MATF_MIPMAP        0x00800000  //ITC_MIPMAP (if RS 13 is set)
#define MATF_IMAGE_ALPHA   0x01000000  //ITC_IMAGE_ALPHA: the alpha comes from the image
#define MATF_ALPHA_FILE    0x02000000  //animated: the alpha images have a file name of their own
#define MATF_2SIDED        0x10000000
#define MATF_CKEY          0x20000000
#define MATF_TXT_ALPHA     0x40000000
#define MATF_80000000      0x80000000  //meaning not known; drawn as transparent (I3D_object::m_AddFGroups)

                              //env types (mat_flags bits 8-10): how the env texture is combined with the
                              // texture; names are guesses from the D3D color operation that
                              // I3D_object::m_RenderFGroup uses
#define ENV_TYPE_FACTOR_ALPHA  1   //D3DTOP_BLENDFACTORALPHA, factor alpha = env_alpha
#define ENV_TYPE_CURRENT_ALPHA 2   //D3DTOP_BLENDCURRENTALPHA
#define ENV_TYPE_MODULATE      3   //D3DTOP_MODULATE
#define ENV_TYPE_MODULATE2X    4   //m_Modulate2X
#define ENV_TYPE_ADD           5   //D3DTOP_ADD

                              //driver time in ms (LS3D name; defined in I3d_driver.cpp)
extern int driverTickTime;

#ifndef GHIDRA_TYPES

class I3D_material{
   friend int __fastcall TestFaceTexel(class I3D_visual*, class I3D_mesh_level*, class I3D_face_group*,
      const struct I3D_triface*, const struct S_vector&, const S_vector&, const S_vector&, const S_vector&,
      const S_vector&, float);
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend int __stdcall TestColTexel(const struct S_vector&, float, class I3D_frame*, void*, void*);
   friend int __stdcall TexelCallback(const struct S_vector&, float, class I3D_frame*, void*, void*);   //T&l.cpp
   friend class I3D_face_group;  //SetMaterial: ref
   friend class I3D_mesh_level;  //reads mat_flags, alpha (AddFGroup)
   friend class I3D_projector;   //ref (SetMaterial, LoadImage)
   friend class I3D_lensflare;   //LoadImage: ref
   friend class I3D_driver;      //DrawSprite
   friend class I3D_object;      //m_AddFGroups: mat_flags, alpha
   friend class I3D_lit_object;  //m_AddFGroups: mat_flags
   friend class I3D_singlemesh;  //m_AddFGroups: mat_flags, alpha
   friend class I3D_morph;    //m_AddFGroups: mat_flags, alpha
   friend class I3D_particle_element_render; //m_AddFGroups: mat_flags
   friend class I3D_billboard;   //m_AddFGroups, m_RenderFGroup: mat_flags, alpha, colors
   friend class I3D_lensflare;   //Draw reads texture
   friend class I3D_part_element_base;   //m_AddFGroups: mat_flags
   friend void __fastcall TransparencyProcess(void*, unsigned int, class I3D_mesh_level*, class I3D_object*,
      class lod*);
   friend bool __fastcall LightingProcess(void*, unsigned int, class I3D_mesh_level*, void*, unsigned int,
      class I3D_object*, const struct S_matrix&, unsigned int, bool, class lod*);
   friend LS3D_RESULT LoadImage(const char*, const _FILETIME*);   //sets mat_flags
   friend bool ClipFacegroups(class I3D_face_group*); //clipping.cpp: mat_flags
protected:
   int ref;                   //+0x04
   unsigned int mat_flags;    //+0x08
   ITexture *texture;         //+0x0c
   ITexture *env_texture;     //+0x10
   S_vector ambient;          //+0x14
   S_vector diffuse;          //+0x20
   S_vector emissive;         //+0x2c
   float alpha;               //+0x38
   float env_alpha;           //+0x3c

   I3D_material();
public:
//----------------------------
// Read the material from LoadImageHandle and create its textures.
   void LoadImage();

//----------------------------
// Alpha of the material (LS3D name).
// LS3DF 0x1002acc0
   const float &GetAlpha() const{ return alpha; }
                              //colors and flags (names from Insanity3D's GetAmbient1, ...)
   const S_vector &GetAmbient() const{ return ambient; }
   const S_vector &GetDiffuse() const{ return diffuse; }
   const S_vector &GetEmissive() const{ return emissive; }
   unsigned int GetMatFlags() const{ return mat_flags; }
                              //LS3D name
   void AddRef(){ ++ref; }

//----------------------------
// Get the texture; an animated material first sets its current frame (name is a guess).
   ITexture *GetTexture(){
      if(mat_flags & MATF_ANIM)
         UpdateTexture();
      return texture;
   }

//----------------------------
// Get the env texture; an animated material first sets its current frame (name is a guess).
   ITexture *GetEnvTexture(){
      if(mat_flags & MATF_ANIM)
         UpdateEnvTexture();
      return env_texture;
   }

   virtual int I3DAPI Release();
   virtual LS3D_RESULT I3DAPI SetAmbient(const S_vector &color);
   virtual LS3D_RESULT I3DAPI SetDiffuse(const S_vector &color);
   virtual LS3D_RESULT I3DAPI SetEmissive(const S_vector &color);
   virtual LS3D_RESULT I3DAPI SetAlpha(float alpha);
   virtual LS3D_RESULT I3DAPI SetTexture(ITexture *tex);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_material *const src);
   virtual LS3D_RESULT I3DAPI Set2Sided();
// LS3DF 0x1004e970
   virtual void I3DAPI UpdateTexture(){}
// LS3DF 0x1004e970
   virtual void I3DAPI UpdateEnvTexture(){}
   virtual LS3D_RESULT I3DAPI SetEnvTexture(ITexture *tex);
   virtual LS3D_RESULT I3DAPI SetEnvTexture(ITexture *tex, unsigned int type, unsigned int mode, float alpha);
// LS3DF 0x1002cd80
   virtual unsigned int I3DAPI IsCkey() const{ return (mat_flags&MATF_CKEY); }
// LS3DF 0x1002cd90
   virtual unsigned int I3DAPI IsAnim() const{ return (mat_flags&MATF_ANIM); }
   virtual LS3D_RESULT I3DAPI SetEnvType(unsigned int type);
   virtual LS3D_RESULT I3DAPI SetEnvMode(unsigned int mode);
   virtual LS3D_RESULT I3DAPI SetEnvTile(unsigned int tile);
   virtual LS3D_RESULT I3DAPI SetEnvAlpha(float alpha);
protected:
// LS3DF 0x1002ae80 I3D_material::`scalar deleting destructor'
                              //last vtable entry (LS3D: ??_GI3D_material@@MAEPAXI@Z, protected)
   virtual ~I3D_material();
};

//----------------------------
                              //animated texture: one ITexture per frame
class I3D_anim_material: public I3D_material{
   std::vector<ITexture*> textures;  //+0x40
   int last_time;             //+0x50, driverTickTime of the last update; 0 = not started
   int time_accum;            //+0x54
   unsigned int curr_frame;   //+0x58
   std::vector<ITexture*> env_textures;  //+0x5c
   int env_last_time;         //+0x6c
   int env_time_accum;        //+0x70
   unsigned int env_curr_frame;  //+0x74
   int loop_start;            //+0x78, -1 = random frame
   int frame_time;            //+0x7c, ms per frame
   int env_loop_start;        //+0x80
   int env_frame_time;        //+0x84

   friend class I3D_driver;   //CreateAnimMaterial
   I3D_anim_material();
public:
//----------------------------
// Read the material and the textures of all frames from LoadImageHandle.
   void LoadImage();

   virtual LS3D_RESULT I3DAPI Duplicate(I3D_material *const src);
   virtual void I3DAPI UpdateTexture();
   virtual void I3DAPI UpdateEnvTexture();
   virtual bool I3DAPI SetCurrentFrame(int frame);
   virtual bool I3DAPI SetEnvCurrentFrame(int frame);
private:
// LS3DF 0x1002b430 I3D_anim_material::`scalar deleting destructor'
   virtual ~I3D_anim_material();   //LS3D: ??_GI3D_anim_material@@EAEPAXI@Z (private)
};

#endif   //!GHIDRA_TYPES

#endif
