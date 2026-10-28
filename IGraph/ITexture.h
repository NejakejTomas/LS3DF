// Texture interface (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (0x1009d8d4, 15 entries; LS3D's AddRef is gone). VC6 puts overloaded
// virtual functions into the vtable in reverse declaration order, so Draw2D(int, int) is declared first.
// Member names are not known unless noted; they describe what the code does with them.

#ifndef __ITEXTURE_H
#define __ITEXTURE_H

#include <windows.h>
#include <d3d8.h>
#include "LS3D.h"
#include "C_string.h"

                              //ITexture flags (+0x30); names not known
#define TEXTF_MANAGED         0x40        //loaded by the texture manager
#define TEXTF_REQUESTED       0x40000000  //waiting in m_RequestRingArray
#define TEXTF_CREATED         0x80000000  //in m_CreatedTextureList

                              //ITexture::Create flags; ITC_EMPTY and ITC_USE_ALPHA are original names (Create's
                              // warnings), the others are guesses
                              //'name' is a BITMAPINFOHEADER in memory, not a file name; CreateITexture passes
                              // it as given and makes a new texture (not shared)
#define ITC_MEM_IMAGE         1
#define ITC_IMAGE_ALPHA       2           //alpha from the image (32 bit, or the top bit of 16 bit)
                              //alpha from alpha_name (CreateITexture sets it when alpha_name is given)
#define ITC_USE_ALPHA         4
                              //texels of the color key are transparent (Create sets it for 16-bit images with
                              // ITC_IMAGE_ALPHA)
#define ITC_COLORKEY          8
                              //16-bit textures: Floyd-Steinberg dithering when converting from ARGB
                              // (m_Convert)
#define ITC_DITHER            0x80
#define ITC_MIPMAP            0x100       //create 'levels' mipmap levels
#define ITC_DXT               0x200       //use the DXT format (m_DXTTexturePixelFormat) if there is one
#define ITC_TRUECOLOR         0x400       //use m_TrueColorTexturePixelFormat if there is one
#define ITC_KEEP_PIXELS       0x1000      //keep the ARGB copy in 'pixels' after creating
#define ITC_HALF_SIZE         0x2000      //half width and height (cache files get an "L")
#define ITC_FILL              0x4000      //ITC_EMPTY: fill the texture with 0
#define ITC_EMPTY             0x8000      //no image, only the texture
#define ITC_NO_ROW_PADDING    0x40000     //LoadImage: .bmp rows are not padded to 4 bytes
#define ITC_UNKNOWN_80000     0x80000     //set for lightmap textures (LightMap::m_CreateLM; meaning not known)
#define ITC_NOT_SHARED        0x200000    //CreateITexture makes a new texture (doesn't share one)
#define ITC_KEEP_SIZE         0x400000    //files: keep the size (no scaling, no power of two)

                              //CompressTexture source formats; names not known
#define CT_FORMAT_A1R5G5B5_OPAQUE   1     //alpha bit ignored (DXT1)
#define CT_FORMAT_A1R5G5B5          2     //DXT1 with 1-bit alpha
#define CT_FORMAT_A4R4G4B4          3     //DXT3

#ifdef GHIDRA_TYPES
struct ITexture;              //the C parser knows no class (only a pointer is needed here)
#else
class ITexture;
class IShow;
#endif
                              //texture manager entry; size not known
struct MANAGED_TEXTURE{
   ITexture *texture;
   char *cache_name;          //texture name with "_1.565" or "_1.DX1" instead of the extension (guess)
   D3DFORMAT format;          //format to create the texture in
   int name_digit;            //value of the last digit of the name without extension
   unsigned int last_use;     //m_TotalFrameCounter when IsAvailable was called
};

                              //texture of one size class, made by CreateAllManagedTextures
struct CREATED_TEXTURE{
   ITexture *texture;         //managed texture that uses it, or NULL
   IDirect3DTexture8 *d3d_texture;
   IDirect3DSurface8 *surface;   //level 0 of d3d_texture
   D3DSURFACE_DESC desc;      //of surface
};

#ifndef GHIDRA_TYPES

class ITexture{
   friend int __fastcall TestFaceTexel(class I3D_visual*, class I3D_mesh_level*, class I3D_face_group*,
      const struct I3D_triface*, const struct S_vector&, const S_vector&, const S_vector&, const S_vector&,
      const S_vector&, float);
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend int __stdcall TestColTexel(const struct S_vector&, float, class I3D_frame*, void*, void*);
   friend int __stdcall TexelCallback(const struct S_vector&, float, class I3D_frame*, void*, void*);   //T&l.cpp
   unsigned short uid;        //+0x04, from m_TextureUID (IGraph::CreateITexture; name is a guess)
   IDirect3DTexture8 *d3d_texture;  //+0x08
   IDirect3DSurface8 *locked_surface;  //+0x0c, between Lock and Unlock
   bool init;                 //+0x10
   int ref;                   //+0x14
   C_string file_name;        //+0x18
   const char *title;         //+0x1c, file_name without the path (CreateITexture compares it with its name)
   C_string alpha_file_name;  //+0x20
   const char *alpha_title;   //+0x24, alpha_file_name without the path
   unsigned short size_x;     //+0x28
   unsigned short size_y;     //+0x2a
   D3DFORMAT format;          //+0x2c
   unsigned int flags;        //+0x30, ITC_... and TEXTF_...
   unsigned int create_flags; //+0x34, flags passed to Create
   unsigned int color_key;    //+0x38, color of palette entry 0 in 'format' (8-bit images, ITC_COLORKEY)
   unsigned int *pixels;      //+0x3c, size_x * size_y ARGB copy (bytes A, R, G, B)
   unsigned short num_levels; //+0x40
   int vram_size;             //+0x44, sum of the levels' D3DSURFACE_DESC::Size
   MANAGED_TEXTURE *managed;  //+0x48

   ITexture();                //private in LS3D (??0ITexture@@AAE@XZ)
   ~ITexture();

//----------------------------
                              //load the texture from the cache file of a DXT texture (name with
                              // "_<levels>[L].DX<format>" instead of the extension, written by Create); false if
                              // not loaded (no file, other version or size); 'format' = CT_FORMAT_...; 'time',
                              // 'alpha_time' = file times of the images (not used: the times in the file are
                              // not compared)
   bool m_TryPresavedDXT(const char *name, const char *alpha_name, int format, FILETIME *time,
      FILETIME *alpha_time);

//----------------------------
                              //the same for a 16-bit texture (cache file "_<levels>[L].565" or ".555")
   bool m_TryPresaved_555_565(const char *name, FILETIME *time);

//----------------------------
                              //convert the ARGB image 'src' (sx * sy, bytes A, R, G, B) into 'dst' in its format
                              // (A8R8G8B8, A4R4G4B4, R5G6B5, X1R5G5B5, A1R5G5B5, L8; others are left as they
                              // are); 'format' = 0 or CT_FORMAT_... (only 0 allows ITC_DITHER)
   bool m_Convert(unsigned char *src, IDirect3DSurface8 *dst, unsigned int sx, unsigned int sy, int format);
   friend class IGraph;
   friend class I3D_material;    //reads flags
   friend class I3D_driver;      //reads size_x, size_y (m_CreateShadowTexture)
   friend class I3D_lit_object;  //reads size_x, size_y (UpdateLMFromRectInfos), uid (m_AddFGroups)
   friend class I3D_landscape;   //reads d3d_texture (m_Render)
   friend class I3D_land_patch;  //reads d3d_texture (m_Render)
   friend class I3D_projector;   //reads d3d_texture (m_RenderFGroup)
   friend class ShadowVisual;    //reads d3d_texture (m_RenderFGroup)
   friend class IShow;           //reads size_x, size_y (m_PrepareVerts)
   friend class LightMap;        //m_CreateLM reads format, size_x, d3d_texture
   friend class litLod;          //postProcess reads size_x, size_y
                              //read format (IShow.cpp)
   friend D3DFORMAT __cdecl CreateRegions(int size_x, int size_y, IShow *show);
   friend void __cdecl CopyFrameToAllTextures(IShow *show);
   friend bool AddTextureToTextureManager(ITexture *tex, const char *name, unsigned int flags);
   friend bool DeleteTextureFromTextureManager(ITexture *tex);
   friend void CloseTextureManager();
   friend void ReleaseAllManagedTextures();
   friend DWORD WINAPI TextureManagerProc(void *param);
   friend int __fastcall GetObjectLOD(class I3D_object*, const float&);   //reads flags
   friend class I3D_object;      //m_AddFGroups reads uid
   friend class I3D_singlemesh;  //m_AddFGroups reads uid
   friend class I3D_morph;    //m_AddFGroups reads uid
   friend class I3D_particle_element_render; //m_AddFGroups reads uid, m_RenderFGroup d3d_texture
   friend class I3D_billboard;   //m_AddFGroups reads uid
   friend class I3D_lensflare;   //Draw reads d3d_texture, size_x, size_y
   friend class I3D_part_element_base;   //m_AddFGroups reads uid
   friend class I3D_scene;       //m_RenderWeatherSystem reads d3d_texture
public:
                              //not virtual in LS3DF (LS3D had it in the vtable); the materials inline it
   int AddRef(){ return ++ref; }

//----------------------------
                              //size of the texture (Insanity3D names; LightMap::m_CreateLM needs the getters)
   unsigned short SizeX1() const{ return size_x; }
   unsigned short SizeY1() const{ return size_y; }

//----------------------------
                              //pixel of 'pixels' at texture coordinates u, v (0 .. 1, clamped to the last column
                              // and row) (name is ours)
   const unsigned char *GetPixel(float u, float v) const{
      unsigned int x = (int)(u * size_x);
      if(x >= size_x - 1u)
         x = size_x - 1;
      unsigned int y = (int)(v * size_y);
      if(y >= size_y - 1u)
         y = size_y - 1;
      return (const unsigned char*)&pixels[size_x * y + x];
   }

   virtual int I3DAPI Release();
   virtual LS3D_RESULT I3DAPI Duplicate(ITexture *src);
   virtual LS3D_RESULT I3DAPI Create(const char *name, const char *alpha_name, unsigned int flags,
      unsigned short sx, unsigned short sy, unsigned short levels);
   virtual bool I3DAPI IsInit();
   virtual void I3DAPI Close();
   virtual LS3D_RESULT I3DAPI Reload();
   virtual void *I3DAPI Lock(RECT *rc, unsigned int &pitch, unsigned short level);
   virtual void I3DAPI Unlock();
   virtual void I3DAPI UpdateToVRAM(RECT *rc);
   virtual LS3D_RESULT I3DAPI Preload();
   virtual bool I3DAPI Fill(RECT *rc, unsigned int color, unsigned short level);
   virtual bool I3DAPI Draw2D(int x, int y);
   virtual bool I3DAPI Draw2D(RECT rc, unsigned int, unsigned int, unsigned int, unsigned int);
   virtual bool I3DAPI SaveToTGA(const char *name);
   virtual bool I3DAPI IsAvailable();
};

                              //image file types (LoadImage, IGraph::GetImageInfo)
enum E_IMAGE_TYPE{
   IMAGE_BMP,
   IMAGE_TGA,
};

#pragma pack(push, 1)
                              //header of a .tga file
struct S_tga_header{
   char id_length;            //bytes of the image ID after the header
   char color_map_type;
   char image_type;
   unsigned char color_map_spec[5];
   short x_origin, y_origin;
   short width, height;
   char bpp;
   unsigned char descriptor;  //TGA_DESC_...
};
#pragma pack(pop)

#define TGA_DESC_RIGHT_TO_LEFT   0x10
#define TGA_DESC_TOP_TO_BOTTOM   0x20

//----------------------------
                              //load a .bmp or .tga image ('name' is a BITMAPINFOHEADER in memory if 'mem_image');
                              // 'sx', 'sy' = 0, or the main image's size for an alpha image; 'flags' = ITC_...;
                              // returns the pixels (rows bottom-up, biXPelsPerMeter = bytes per row), the palette
                              // (8 bit, 4 bytes per entry: B, G, R, -), the header and the file time;
                              // 'file_handle' = open file from IGraph::GetImageInfo or -1
bool LoadImage(const char *name, unsigned int sx, unsigned int sy, unsigned int flags, void **pixels,
   void **palette, BITMAPINFOHEADER *bmi, bool mem_image, FILETIME *time, int file_handle);

                              //texture manager (ITexture.cpp)
bool AddTextureToTextureManager(ITexture *tex, const char *name, unsigned int flags);
bool DeleteTextureFromTextureManager(ITexture *tex);
void CloseTextureManager();

//----------------------------
                              //thread of the texture manager: loads the requested textures
DWORD WINAPI TextureManagerProc(void *param);

//----------------------------
                              //release all textures made by CreateAllManagedTextures
void ReleaseAllManagedTextures();

//----------------------------
                              //(re)create the textures of all size classes in video memory, up to
                              // m_MaxAllocatedVRAM bytes each; 'flags' = IGINIT_...
void CreateAllManagedTextures(unsigned int flags);

//----------------------------
                              //compress the 16-bit 'src' into the DXT surface 'dst' (both of the same size);
                              //'name' is only for the debug output; 'format' = CT_FORMAT_...
bool CompressTexture(const char *name, int format, IDirect3DSurface8 *src, IDirect3DSurface8 *dst);

#endif   //!GHIDRA_TYPES

#endif
