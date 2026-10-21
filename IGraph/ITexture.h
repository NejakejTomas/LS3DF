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

                              //ITexture::Create flags; names not known
#define TEXTCF_DXT            0x200       //use the DXT format (m_DXTTexturePixelFormat) if there is one

                              //CompressTexture source formats; names not known
#define CT_FORMAT_A1R5G5B5_OPAQUE   1     //alpha bit ignored (DXT1)
#define CT_FORMAT_A1R5G5B5          2     //DXT1 with 1-bit alpha
#define CT_FORMAT_A4R4G4B4          3     //DXT3

#ifdef GHIDRA_TYPES
struct ITexture;              //the C parser knows no class (only a pointer is needed here)
#else
class ITexture;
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
   unsigned short uid;        //+0x04, from m_TextureUID (IGraph::CreateITexture; name is a guess)
   IDirect3DTexture8 *d3d_texture;  //+0x08
   IDirect3DSurface8 *locked_surface;  //+0x0c, between Lock and Unlock
   bool init;                 //+0x10
   int ref;                   //+0x14
   C_string file_name;        //+0x18
   int unknown_1c;
   C_string alpha_file_name;  //+0x20, probably (Create takes two names)
   int unknown_24;
   unsigned short size_x;     //+0x28
   unsigned short size_y;     //+0x2a
   D3DFORMAT format;          //+0x2c
   unsigned int flags;        //+0x30, TEXTF_...
   unsigned int create_flags; //+0x34, flags passed to Create
   int unknown_38;
   unsigned int *pixels;      //+0x3c, size_x * size_y ARGB copy
   unsigned short num_levels; //+0x40
   int unknown_44;
   MANAGED_TEXTURE *managed;  //+0x48

   ITexture();                //private in LS3D (??0ITexture@@AAE@XZ)
   ~ITexture();
   friend class IGraph;
   friend class I3D_material;    //reads flags
   friend class I3D_driver;      //reads size_x, size_y (m_CreateShadowTexture)
   friend class I3D_lit_object;  //reads size_x, size_y (UpdateLMFromRectInfos)
   friend bool AddTextureToTextureManager(ITexture *tex, const char *name, unsigned int flags);
   friend bool DeleteTextureFromTextureManager(ITexture *tex);
   friend void CloseTextureManager();
   friend void ReleaseAllManagedTextures();
public:
                              //not virtual in LS3DF (LS3D had it in the vtable); the materials inline it
   int AddRef(){ return ++ref; }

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
