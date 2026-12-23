// Lights (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_light 0x1009bc88, 27 entries): LS3D's order without AddRef and
// DebugDraw. VC6 puts overloaded virtual functions into the vtable in reverse declaration order (SetColor).

#ifndef __I3D_LIGHT_H
#define __I3D_LIGHT_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

                              //only verified values; I3DLIGHT_SPOT: name and value as in Insanity3D, the
                              // cone values are computed for it
enum I3D_LIGHTTYPE{
   I3DLIGHT_NULL = 0,
   I3DLIGHT_POINT = 1,       //names of 1, 3, 4 from Insanity3D; use in I3D_shadow::UpdateShadowBox fits
   I3DLIGHT_SPOT = 2,
   I3DLIGHT_DIRECTIONAL = 3,
   I3DLIGHT_AMBIENT = 4,
                              //fog lights: linear, exponential, exponential squared fog (names are guesses)
   I3DLIGHT_FOG = 5,
   I3DLIGHT_FOG_EXP = 6,
   I3DLIGHT_FOG_EXP2 = 7,
   I3DLIGHT_8 = 8,            //name not known; UpdateShadowBox treats it as a point light that casts no shadow
};

                              //I3D_light::mode flags used by VertexLightingProcess
#define I3DLIGHTMODE_LIGHTMAP 0x00000002  //lights lightmaps (name and value as in Insanity3D)
#define I3DLIGHTMODE_LM_SHADOW 0x00000020 //casts shadows on lightmaps (name is a guess)

#ifndef GHIDRA_TYPES

class I3D_sector;

                              //size 0x1f0 (operator new in I3D_driver::CreateFrame)
class I3D_light: public I3D_frame{
   friend class I3D_driver;   //CreateFrame
   friend class I3D_sector;   //DeleteLight reads ltype and light_sectors
   friend class I3D_scene;    //GetLightness
   friend class I3D_shadow;   //UpdateShadowBox
   friend void __fastcall VertexLightingProcess(struct S_vector&, struct S_vector, struct S_vector, class I3D_material*,
      class I3D_scene*, unsigned int, bool*, class I3D_frame*, int);   //lightmap lights
   friend void __fastcall FogProcess(unsigned char*, float*, unsigned int, unsigned int, I3D_light*, int);
   friend bool __fastcall LightingProcess(void*, unsigned int, class I3D_mesh_level*, void*, unsigned int,
      class I3D_object*, const struct S_matrix&, unsigned int, bool, class lod*);
protected:
   C_list<I3D_sector*> light_sectors;  //+0x140, sectors the light is in (member names from Insanity3D)
   unsigned int mode;         //+0x150
   I3D_LIGHTTYPE ltype;       //+0x154
   float power;               //+0x158
   S_vector color;            //+0x15c
   float range_n, range_f;    //+0x168
   float cone_in, cone_out;   //+0x170
   S_vector world_pos;        //+0x178 (names are guesses; I3D_scene::GetLightness)
   S_vector world_dir;        //+0x184
   S_vector scaled_color;     //+0x190, color * power
   float range_n_scaled;      //+0x19c, range_n * world_scale (names of the scaled values are guesses)
   float cos_cone_out;        //+0x1a0, cos(cone_out / 2)
   unsigned char unknown_1a4[0x1b0 - 0x1a4];
   float cos_cone_in;         //+0x1b0, cos(cone_in / 2)
   unsigned char unknown_1b4[0x1c0 - 0x1b4];
   float cone_k;              //+0x1c0, 1 / (cos_cone_in - cos_cone_out), or 0
   unsigned char unknown_1c4[0x1d0 - 0x1c4];
   float range_f_scaled;      //+0x1d0, range_f * world_scale
   float range_delta;         //+0x1d4, range_f_scaled - range_n_scaled
   float range_f_scaled_2;    //+0x1d8, range_f_scaled squared
   float spot_radius;         //+0x1dc, spot lights only (name is a guess)
   S_vector spot_pos;         //+0x1e0, world pos + world z axis * spot_radius_scaled (names are guesses)
   float spot_radius_scaled;  //+0x1ec, spot_radius * world_scale

                              //types 5, 6, 7 are kept in other sector lists (SetLightType) and use ranges in
                              // percent (SetRange); Insanity3D calls this IsFogType (there with other values)
   static bool IsFogType(I3D_LIGHTTYPE t){ return (t == 5 || t == 6 || t == 7); }
                              //radius of the spot light cone at range_f
   void UpdateSpotRadius(){
      if(ltype == I3DLIGHT_SPOT)
         spot_radius = range_f / (2.0f * sin((PI - cone_out * .5f) * .5f));
   }

private:
   I3D_light();
public:
                              //sum of the scaled color components (name is a guess; I3D_shadow::UpdateShadowBox)
   float GetPower() const{ return scaled_color.x + scaled_color.y + scaled_color.z; }
   I3D_LIGHTTYPE GetLightType() const{ return ltype; }   //name from Insanity3D's GetLightType1
                              //sectors the light is in (Insanity3D names), far range (name ours)
   int NumLightSectors() const{ return light_sectors.size(); }
   I3D_sector *const *GetLightSectors() const{ return light_sectors.begin(); }
   float GetRangeF() const{ return range_f; }

   virtual void I3DAPI SetOn(bool on);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
// LS3DF 0x10020740 I3D_light::`scalar deleting destructor'
   virtual ~I3D_light();      //LS3D: ??_GI3D_light@@EAEPAXI@Z

//----------------------------
// Mark the light and its sectors as changed and update the world values of the light type (position,
// direction, scaled ranges, cone); a fog light sets or clears the fog light of its sectors.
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
