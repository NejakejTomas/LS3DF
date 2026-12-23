// Graphics interface (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (75 entries); signatures from LS3D's mangled names. LS3DF has 5 methods that
// LS3D doesn't have (GetInitDesc, GetAscii, GetBufferedKey, ClearBufferedKeys, GetKeyName); the names are guesses or
// from Insanity3D (docs/data/ls3df_names.tsv). VC6 puts overloaded virtual
// functions into the vtable in reverse declaration order (CreateITexture).

#ifndef __IGRAPH_H
#define __IGRAPH_H

#include <windows.h>
#include <d3d8.h>
#include "LS3D.h"

#ifndef GHIDRA_TYPES
class IShow;
class ITexture;
#endif

                              //size 0x38 (Init copies it into m_InitDesc); member names are guesses
struct IGRAPH_INIT_DESC{
   HINSTANCE hinstance;       //of the application, for the window class
   unsigned int adapter;      //D3D adapter number
   int pos_x, pos_y;          //window position (windowed mode)
   unsigned int size_x, size_y;  //client size of the window, or the screen mode
   RECT child_rect;           //child window (IGINIT_CHILD_WINDOW): left, top, width, height
   unsigned char bpp;         //+0x28, 16 or 32; returned by BPP
   unsigned char refresh_rate;   //+0x29, refresh rate of the screen mode (0 = default)
   char unknown_2a[2];
   unsigned int flags;        //+0x2c, IGINIT_...
   HMENU menu;                //+0x30, menu of the main window (IGINIT_MENU), or NULL to load it from the DLL
                              //+0x34, called by ReportError, NULL = none (name is a guess, after Insanity3D's
                              // IG_INIT::log_func)
   void (__cdecl *error_func)(LS3D_RESULT err, int severity, const char *text);
};

                              //IGRAPH_INIT_DESC flags; names are guesses
#define IGINIT_FULLSCREEN     2           //full screen (else a window)
#define IGINIT_TRIPLEBUFFER   4           //two back buffers (full screen)
#define IGINIT_MENU           8           //the window has a menu
#define IGINIT_HW_TRANSFORM   0x10        //use hardware T&L if the device has it
                              //sleep while the window is not active (name is a guess, after Insanity3D's
                              // IG_SUSPENDINACTIVE)
#define IGINIT_SUSPEND_INACTIVE  0x20
#define IGINIT_VERBOSE        0x40        //more output to the log (display modes, FSAA, texture compression)
#define IGINIT_CHILD_WINDOW   0x80        //render into a child window (child_rect)
#define IGINIT_VSYNC          0x100       //wait for the vertical retrace (full screen)
#define IGINIT_LOCKABLE_ZBUFFER  0x400    //use D3DFMT_D16_LOCKABLE
#define IGINIT_REF_DEVICE     0x800       //reference rasterizer
#define IGINIT_FSAA_2         0x1000      //2 samples full scene antialiasing
#define IGINIT_FSAA_4         0x2000      //4 samples full scene antialiasing
#define IGINIT_MULTIPASS      0x4000      //multipass rendering (set by Init for weak devices)
#define IGINIT_UNKNOWN_8000   0x8000      //Init sets IGPROB_ALWAYS_CLIP
#define IGINIT_NO_DEBUG_KEYS  0x10000     //no Ctrl+Alt+left Shift+F11/F12 switches (UpdateKeyboardData)
#define IGINIT_DXT_TEXTURES   0x80000     //managed textures use the DXT format, if there is one
#define IGINIT_TEXTURE_MANAGER   0x100000 //textures are loaded by the texture manager

                              //copied into a D3DVIEWPORT8 by SetViewPort; member names are guesses
struct LS3D_VIEWPORT{
   unsigned int x, y;
   unsigned int size_x, size_y;
   float min_z, max_z;
};

                              //same layout as D3DGAMMARAMP
struct LS3DGAMMARAMP{
   unsigned short red[256];
   unsigned short green[256];
   unsigned short blue[256];
};

                              //render states of SetState; value names are guesses
enum DX_STATE{
   DXS_ALPHA,                 //ALPHA_STATE (alpha blending and alpha test)
   DXS_BLEND,                 //BLEND_STATE (blend factors)
   DXS_CLIP,                  //CLIP_STATE, 1 = clipping on
   DXS_CULL,                  //D3DCULL
   DXS_COLOROP,               //D3DTEXTUREOP of texture stage 0
   DXS_COLOROP1,              //D3DTEXTUREOP of texture stage 1
   DXS_COLOROP2,              //D3DTEXTUREOP of texture stage 2
   DXS_ALPHAOP,               //D3DTEXTUREOP (alpha) of texture stage 0
   DXS_ZBIAS,
   DXS_ADDRESSU,              //D3DTEXTUREADDRESS of texture stage 0
   DXS_ADDRESSV,              //D3DTEXTUREADDRESS of texture stage 0 (SetState sets ADDRESSU, as LS3D)
   DXS_ALPHAREF,
   DXS_ZCOMPARE,              //0 = always, else less or equal
   DXS_ZWRITE,                //LS3DF only
   DXS_ZENABLE,               //LS3DF only
   DXS_CLAMP,                 //texture stage 0: 0 = wrap, else clamp
   DXS_FOG,                   //0 = off, else on
};

                              //KeyboardInit flags; names are guesses
#define IGKEYB_EXCLUSIVE      1           //DirectInput exclusive mode
#define IGKEYB_BUFFERED       2           //ReadKey returns the keys of WM_KEYDOWN / WM_CHAR messages

                              //SaveShot flags; names are guesses
#define IGSHOT_MEMORY         1           //copy the image into memory instead of a file
#define IGSHOT_24BIT          0x20000     //IGSHOT_MEMORY: convert 16-bit and 32-bit pixels to 24 bits
#define IGSHOT_ZBUFFER        0x100000    //save the z-buffer too

                              //value names not known; DrawPrimitiveList maps them to D3DPRIMITIVETYPE
enum PRIMITIVE_TYPE{
   PT_POINTLIST,
   PT_LINELIST,
   PT_LINESTRIP,
   PT_TRIANGLELIST,
   PT_TRIANGLEFAN,
   PT_TRIANGLESTRIP,
   PT_UNKNOWN_6,              //drawn as D3DPT_POINTLIST
};

                              //value names not known
enum LS3D_STREAM_TYPE{
   ST_LVERTEX,                //vertex shader m_LVertexVS, stride 24
   ST_TLVERTEX,               //TLVERTEX, stride 32
};

#ifndef GHIDRA_TYPES

                              //flags of IGraph::Clear (names ours)
#define IGCLEAR_TARGET 1
#define IGCLEAR_ZBUFFER 2

class IGraph{
public:
   virtual IShow *I3DAPI CreateIShow();
   virtual ITexture *I3DAPI CreateITexture();
   virtual LS3D_RESULT I3DAPI CreateITexture(char *name, char *alpha_name, unsigned int flags, ITexture **tex);
   virtual bool I3DAPI SetTexture(ITexture *tex);
   virtual void *I3DAPI GetMainHWND();
   virtual void *I3DAPI GetChildHWND();
   virtual void I3DAPI SetAppName(const char *name);
   virtual void __cdecl SetAppNameDebug(const char *format, ...);
   virtual const char *I3DAPI GetAppName();
   virtual bool I3DAPI AddDlgHWND(void *hwnd);
   virtual bool I3DAPI DeleteDlgHWND(void *hwnd);
   virtual void I3DAPI ProcessWinMessages();
   virtual void I3DAPI Clear(unsigned int, float, unsigned int);
   virtual void I3DAPI BeginScene();
   virtual void I3DAPI EndScene();
   virtual void I3DAPI Present();
   virtual void I3DAPI ResetRenderProps();
   virtual void I3DAPI SetState(DX_STATE state, unsigned int value);
   virtual unsigned int I3DAPI GetState(DX_STATE state);
   virtual LS3D_RESULT I3DAPI SetViewPort(LS3D_VIEWPORT *vp);
   virtual LS3D_VIEWPORT *I3DAPI GetViewPort();
   virtual void I3DAPI SetWorldMatrix(const S_matrix &m);
   virtual LS3D_RESULT I3DAPI DrawPrimitiveList(PRIMITIVE_TYPE type, unsigned int num_primitives, void *verts,
      LS3D_STREAM_TYPE stream_type);
   virtual LS3D_RESULT I3DAPI DrawIndexedPrimitiveList(PRIMITIVE_TYPE type, unsigned int num_vertices,
      void *indices, unsigned int num_primitives, void *verts, LS3D_STREAM_TYPE stream_type);
   virtual LS3D_RESULT I3DAPI Init(IGRAPH_INIT_DESC *desc);
   virtual IGRAPH_INIT_DESC *I3DAPI GetInitDesc();   //returns &m_InitDesc
   virtual bool I3DAPI IsInit();
   virtual void I3DAPI Close();
   virtual int I3DAPI Scrn_sx();
   virtual int I3DAPI Scrn_sy();
   virtual int I3DAPI BPP();
   virtual D3DFORMAT I3DAPI GetD3DFormat();
   virtual const char *I3DAPI GetFormatName(D3DFORMAT format) const;
                              //size and bits per pixel of a .bmp or .tga file; 'flags' bit 1: return I3D_OK and
                              // do nothing (meaning not known); 'file_handle' (if not NULL) gets the open file,
                              // at its start (else the file is closed)
   virtual LS3D_RESULT I3DAPI GetImageInfo(const char *name, unsigned short &sx, unsigned short &sy,
      unsigned char &bpp, unsigned int flags, int *file_handle);
                              //save the render target (or 'rc' of it; right and bottom are the size) as a .tga
                              // file, as a .rla file with the z-buffer (IGSHOT_ZBUFFER; the name's extension is
                              // replaced), or into memory (IGSHOT_MEMORY: 'name' is the pixel buffer, 'z_buffer'
                              // gets the z-buffer with IGSHOT_ZBUFFER); 'flags' = IGSHOT_...; LS3D has no 'z_buffer'
   virtual bool I3DAPI SaveShot(const char *name, RECT *rc, unsigned int flags, void *z_buffer);
   virtual LS3D_RESULT I3DAPI KeyboardInit(unsigned int flags);
   virtual bool I3DAPI IsKeyboardInit();
   virtual void I3DAPI KeyboardClose();
   virtual LS3D_RESULT I3DAPI UpdateKeyboardData();
                              //DIK_... of a key pressed since the last UpdateKeyboardData (not a shift key), or
                              // the buffered key (IGKEYB_BUFFERED); 0 = none. LS3D returns unsigned char; LS3DF's
                              // callers test all 32 bits (IShow::RenderVideoUntilKeyPressOrEnd)
   virtual unsigned int I3DAPI ReadKey();
   virtual unsigned int I3DAPI GetAscii();
   virtual unsigned int I3DAPI GetBufferedKey();
   virtual void I3DAPI ClearBufferedKeys();
   virtual bool I3DAPI TestKey(unsigned char key);
   virtual LS3D_RESULT I3DAPI DefineKeys(const char *, unsigned int);
   virtual __int64 I3DAPI ReadKeys();
   virtual bool I3DAPI KeyShift();
   virtual bool I3DAPI KeyCtrl();
   virtual bool I3DAPI KeyAlt();
   virtual unsigned int I3DAPI GetShiftKeys(bool);
   virtual unsigned char I3DAPI TranslateKey(unsigned char key, unsigned int);
                              //DirectInput name of the key (DIK_...) in a static buffer; NULL without keyboard
                              // or on error
   virtual const wchar_t *I3DAPI GetKeyName(unsigned int key);
   virtual LS3D_RESULT I3DAPI MouseInit(unsigned int flags);
   virtual bool I3DAPI IsMouseInit();
   virtual void I3DAPI MouseClose();
   virtual LS3D_RESULT I3DAPI UpdateMouseData();
                              //mouse movement since the last UpdateMouseData (z = wheel)
   virtual int I3DAPI Mouse_rx();
   virtual int I3DAPI Mouse_ry();
   virtual int I3DAPI Mouse_rz();
                              //set m_MousePos to a client area position; windowed mode converts it to a
                              // screen position (stored too); mode 0 also moves the cursor
   virtual void I3DAPI SetMousePos(int x, int y);
                              //m_MousePos
   virtual int I3DAPI Mouse_x();
   virtual int I3DAPI Mouse_y();
   virtual unsigned int I3DAPI GetMouseButtons();
   virtual void I3DAPI NullTimer();
   virtual unsigned int I3DAPI GetTimer(unsigned int, unsigned int);
   virtual LS3D_RESULT I3DAPI AddMapsDir(const char *dir, bool recursive);
   virtual LS3D_RESULT I3DAPI DeleteMapsDir(const char *dir);
   virtual void I3DAPI ClearMapDirs();
   virtual ITexture **I3DAPI GetCachedTextures();
   virtual unsigned int I3DAPI GetCachedTextureCnt();
   virtual ITexture **I3DAPI GetUncachedTextures();
   virtual unsigned int I3DAPI GetUncachedTextureCnt();
   virtual bool I3DAPI SetGammaRamp(LS3DGAMMARAMP *ramp, unsigned int);
   virtual bool I3DAPI GetGammaRamp(LS3DGAMMARAMP *ramp);
                              //resize a 24-bit or 32-bit image ('bpp' 3 or 4); '*dst' NULL = allocate it
                              // (new[]); 'filter' and a smaller image: box filter, else nearest pixel
   virtual bool I3DAPI ResizeImage(int src_sx, int src_sy, unsigned int src_pitch, unsigned char *src,
      int dst_sx, int dst_sy, unsigned int dst_pitch, unsigned char **dst, unsigned int bpp, int filter);
private:
   friend class BreBre;       //creates and deletes it (Globals.cpp)
   IGraph();                  //private in LS3D (??0IGraph@@AAE@XZ)
   ~IGraph();                 //not virtual, private in LS3D (??1IGraph@@AAE@XZ)
};

#endif   //!GHIDRA_TYPES

#endif
