#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <d3d8.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "C_string.h"
#include "IGraph\ITexture.h"
#include "IGraph\IShow.h"
#include "I3D\I3d_driver.h"
#include "I3D\VBManager.h"
#include "I3D\IBManager.h"
#include "cpuid.h"
#include "ISnd\IS_driver.h"
#include <dxerr8.h>
#include <string.h>
#include <time.h>
#ifndef NO_LINE_DIRECTIVES
#line 24 "C:\\MyProjects\\engine8\\IGraph\\IGraph.cpp"
#endif

                              //rw_data.dll (LS3D: _dtaOpen@8, _dtaRead@12, _dtaSeek@12, _dtaClose@4)
extern "C" int __stdcall dtaOpen(const char *name, int mode);
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
extern "C" int __stdcall dtaSeek(int handle, int pos, int mode);
extern "C" int __stdcall dtaClose(int handle);

                              //names from LS3D publics
unsigned int m_AlphaRefValue = 32;     //LS3DF 0x100a9948
D3DDEVTYPE m_D3DDevType = D3DDEVTYPE_HAL; //LS3DF 0x100a994c
unsigned int m_CurrZCompare = 1;       //LS3DF 0x100a9950
unsigned int m_TotalFrameCounter = 1;  //LS3DF 0x100a9954

                              //DirectInput key -> character, used by TranslateKey; no name in LS3D publics
struct S_key_translate{
   unsigned char key;         //DIK_...
   unsigned char normal;
   unsigned char shifted;
};

static S_key_translate key_translate_table[] = {   //LS3DF 0x100a9958
   {0x39, ' ', ' '}, {0x0b, '0', ')'}, {0x02, '1', '!'}, {0x03, '2', '@'}, {0x04, '3', '#'}, {0x05, '4', '$'},
   {0x06, '5', '%'}, {0x07, '6', '^'}, {0x08, '7', '&'}, {0x09, '8', '*'}, {0x0a, '9', '('}, {0x1e, 'a', 'A'},
   {0x30, 'b', 'B'}, {0x2e, 'c', 'C'}, {0x20, 'd', 'D'}, {0x12, 'e', 'E'}, {0x21, 'f', 'F'}, {0x22, 'g', 'G'},
   {0x23, 'h', 'H'}, {0x17, 'i', 'I'}, {0x24, 'j', 'J'}, {0x25, 'k', 'K'}, {0x26, 'l', 'L'}, {0x32, 'm', 'M'},
   {0x31, 'n', 'N'}, {0x18, 'o', 'O'}, {0x19, 'p', 'P'}, {0x10, 'q', 'Q'}, {0x13, 'r', 'R'}, {0x1f, 's', 'S'},
   {0x14, 't', 'T'}, {0x16, 'u', 'U'}, {0x2f, 'v', 'V'}, {0x11, 'w', 'W'}, {0x2d, 'x', 'X'}, {0x15, 'y', 'Y'},
   {0x2c, 'z', 'Z'}, {0x52, '0', '0'}, {0x4f, '1', '1'}, {0x50, '2', '2'}, {0x51, '3', '3'}, {0x4b, '4', '4'},
   {0x4c, '5', '5'}, {0x4d, '6', '6'}, {0x47, '7', '7'}, {0x48, '8', '8'}, {0x49, '9', '9'}, {0x37, '*', '*'},
   {0x4e, '+', '+'}, {0x4a, '-', '-'}, {0x53, '.', '.'}, {0xb5, '/', '/'}, {0x27, ';', ':'}, {0x0d, '=', '+'},
   {0x33, ',', '<'}, {0x0c, '-', '_'}, {0x34, '.', '>'}, {0x35, '/', '?'}, {0x29, '`', '~'}, {0x1a, '[', '{'},
   {0x2b, '\\', '|'}, {0x1b, ']', '}'}, {0x28, '\'', '"'}, {0, 0, 0},
};

                              //globals with dynamic initializers, in LS3DF's order (as in LS3D)
// LS3DF 0x1006bd40 `dynamic initializer for 'm_DlgHWndList''
C_list<void*> m_DlgHWndList;       //LS3DF 0x101c5424
                              //one declaration: LS3DF sets up both in one dynamic initializer (as LS3D)
// LS3DF 0x1006bd90 `dynamic initializer for 'm_AppName''
C_string m_AppName,                //LS3DF 0x101c5420
   m_OldAppName;                   //LS3DF 0x101c5484, window title before the sleeping mark was added
// LS3DF 0x1006bde0 `dynamic initializer for 'm_AdapterModeList''
C_list<D3DDISPLAYMODE> m_AdapterModeList;   //LS3DF 0x101c599c, sorted, without refresh rates
// LS3DF 0x1006be30 `dynamic initializer for 'm_AdapterFormatList''
C_list<D3DFORMAT> m_AdapterFormatList;      //LS3DF 0x101c594c, formats of m_AdapterModeList
// LS3DF 0x1006be80 `dynamic initializer for 'm_CachedTextureList''
C_list<ITexture*> m_CachedTextureList(1024);    //LS3DF 0x101c5448
// LS3DF 0x1006bed0 `dynamic initializer for 'm_UncachedTextureList''
C_list<ITexture*> m_UncachedTextureList(1024);  //LS3DF 0x101c5438
// LS3DF 0x1006bf20 `dynamic initializer for 'm_MapsList''
C_list<char*> m_MapsList;          //LS3DF 0x101c5708, texture folders (each ends with a backslash)

HWND m_MainHWnd;                   //LS3DF 0x101c5458
unsigned int m_MouseMode;          //LS3DF 0x101c5468
D3DVIEWPORT8 m_D3DViewPort8;       //LS3DF 0x101c5590
IGRAPH_INIT_DESC m_InitDesc;       //LS3DF 0x101c55bc
unsigned char m_ReadKeysBuffer[64];   //LS3DF 0x101c55f8, keys set by DefineKeys
unsigned int m_HardwareCaps;       //LS3DF 0x101c563c
D3DFORMAT m_TexturePixelFormat;    //LS3DF 0x101c5638
D3DFORMAT m_DXTTexturePixelFormat; //LS3DF 0x101c540c, 0 = no DXT format
IDirectInputDevice8 *m_pDIMouse8;  //LS3DF 0x101c595c
                              //explicitly initialized: LS3DF has them after the other globals of the
                              // object, in this order (docs/codegen.md, "Order of globals in .bss")
bool m_Sleeping = false;           //LS3DF 0x101c59ac, window inactive (IGINIT_SUSPEND_INACTIVE)
bool m_DisableSleeping = false;    //LS3DF 0x101c59ad
unsigned short m_TextureUID = 0;   //LS3DF 0x101c59ae
bool m_InitIsOK = false;           //LS3DF 0x101c59b0
bool m_KeyboardInitIsOK = false;   //LS3DF 0x101c59b1
bool m_MouseInitIsOK = false;      //LS3DF 0x101c59b2
bool m_SceneBegun = false;         //LS3DF 0x101c59b3
unsigned long m_TransVS = 0;       //LS3DF 0x101c59b4
unsigned long m_LVertexVS = 0;     //LS3DF 0x101c59b8
unsigned long m_LVertex2VS = 0;    //LS3DF 0x101c59bc
unsigned long m_RenderPropsStateBlock = 0;   //LS3DF 0x101c59c0
                              //FPS counter drawn by Present (names are guesses)
static unsigned int m_FPSFrameCount = 0; //LS3DF 0x101c59c4, frames since m_FPSTicksBegin
static unsigned int m_FPS = 0; //LS3DF 0x101c59c8
static bool m_ShowFPS = false; //LS3DF 0x101c59cc, switched by UpdateKeyboardData
bool m_F11Switch = false;          //LS3DF 0x101c59cd, switched by UpdateKeyboardData; nothing reads it (name is a guess)
bool m_TextureManagerThreadCanRun = false;   //LS3DF 0x101c59ce
HANDLE m_hTextureManager = NULL;   //LS3DF 0x101c59d0
unsigned int m_InternalTimer;      //LS3DF 0x101c52b8
CRITICAL_SECTION m_TextureManagerCriticalSection;  //LS3DF 0x101c52a0
VERTEX_FORMAT m_CurrVertexFormat;  //LS3DF 0x101c5480
unsigned char m_KeyboardData[256]; //LS3DF 0x101c5300, DirectInput keyboard state
IDirectInputDevice8 *m_pDIKeyboard8;  //LS3DF 0x101c5434
DIMOUSESTATE m_MouseData;          //LS3DF 0x101c56f0
IDirect3DDevice8 *m_pD3DDevice8;   //LS3DF 0x101c597c
D3DCULL m_CurrCullState;           //LS3DF 0x101c558c
D3DCULL m_CullMode;                //LS3DF 0x101c5944
FOG_STATE m_CurrFogState;          //LS3DF 0x101c5930
FOG_TYPE m_CurrFogType;            //LS3DF 0x101c55f4
float m_CurrFogEnd;                //LS3DF 0x101c55a8
float m_CurrFogStart;              //LS3DF 0x101c5968
unsigned int m_CurrFogColor;       //LS3DF 0x101c52f8
                              //not used (LS3D publics)
unsigned int m_CurrFogColorH;      //LS3DF 0x101c5948
unsigned int m_TickCountFromInit;  //LS3DF 0x101c5470
CLIP_STATE m_CurrClipState;        //LS3DF 0x101c5934
ALPHA_STATE m_CurrAlphaState;      //LS3DF 0x101c5704
                              //vertex and index buffers shared by DrawIndexedPrimitiveList (LS3D names;
                              // member names are guesses)
HWND m_ChildHWnd;                  //LS3DF 0x101c5408
IDirect3D8 *m_pD3D8;               //LS3DF 0x101c547c
unsigned int m_MaxTextureWidth;    //LS3DF 0x101c593c
unsigned int m_MaxTextureHeight;   //LS3DF 0x101c5588
D3DPRESENT_PARAMETERS m_D3DPresentParams;  //LS3DF 0x101c52c0
unsigned char m_OldKeyboardData[256];  //LS3DF 0x101c5488
COMPLETE_VB_STRUCT m_GlobalComplVBStr;  //LS3DF 0x101c55b0
COMPLETE_IB_STRUCT m_GlobalComplIBStr;  //LS3DF 0x101c5990
                              //names not known: chosen so that their .bss hash puts them at LS3DF's place
                              // (tools/bss_hash.py), here and below where marked "hash-fitted name"
unsigned int m_VBCurr;             //LS3DF 0x101c5978, vertices used in m_GlobalComplVBStr (hash-fitted name)
unsigned int m_IBufferCurr;        //LS3DF 0x101c5410, indices used in m_GlobalComplIBStr (hash-fitted name)
                              //sizes of the global buffers (names are guesses)
#define GLOBAL_VB_NUM_VERTICES 15000
#define GLOBAL_IB_NUM_INDICES 45000
IDirectInput8 *m_pDI8;             //LS3DF 0x101c55ac
POINT m_MousePos;                  //LS3DF 0x101c5988
bool m_LeftHandedMouse;            //LS3DF 0x101c5404
BLEND_STATE m_CurrBlendState;      //LS3DF 0x101c5474
D3DTEXTUREOP m_CurrColorOp;        //LS3DF 0x101c545c
D3DTEXTUREOP m_CurrAlphaOp;        //LS3DF 0x101c5974
D3DTEXTUREOP m_CurrColorOp1;       //LS3DF 0x101c5960
D3DTEXTUREOP m_CurrColorOp2;       //LS3DF 0x101c5964
int m_CurrZBias;                   //LS3DF 0x101c52fc
D3DTEXTUREADDRESS m_CurrAddressU;  //LS3DF 0x101c5980
D3DTEXTUREADDRESS m_CurrAddressV;  //LS3DF 0x101c5984
unsigned int m_ProblemFlags;       //LS3DF 0x101c5970, known problems of the device (IGPROB_...)
D3DTEXTUREOP m_Modulate2X;         //LS3DF 0x101c5400, D3DTOP_MODULATE if the device has no MODULATE2X
D3DFORMAT m_Alpha1TexturePixelFormat;    //LS3DF 0x101c5460
D3DFORMAT m_AlphaTexturePixelFormat;     //LS3DF 0x101c5464
D3DFORMAT m_TrueColorTexturePixelFormat; //LS3DF 0x101c52f4, 0 = none
D3DFORMAT m_DXTAlphaTexturePixelFormat;  //LS3DF 0x101c5700, 0 = none
DWORD m_TextureManagerThreadID;    //LS3DF 0x101c5938
// LS3DF 0x1006bf70 `dynamic initializer for 'm_FPSTicksBegin''
static DWORD m_FPSTicksBegin = timeGetTime(); //LS3DF 0x101c596c, start of the current second (hash-fitted name)
                              //keyboard (hash-fitted names)
unsigned int m_KeyFlags;           //LS3DF 0x101c52bc, IGKEYB_... of KeyboardInit
unsigned int m_BufDIKey;           //LS3DF 0x101c5478, DIK_... from window messages, returned by ReadKey (IGKEYB_BUFFERED)
unsigned int m_WmCharacter;        //LS3DF 0x101c5940, character of m_BufDIKey
unsigned int m_RetChar;            //LS3DF 0x101c546c, character of the key ReadKey returned last (GetAscii)
unsigned int m_KeyBuffer[32];      //LS3DF 0x101c5670, key queue of GetBufferedKey
DIDEVCAPS m_MouseCaps;             //LS3DF 0x101c5640 (LS3D name)

extern unsigned int ZBufferEnable; //I3d_driver.cpp; D3DZB_... used when the z-buffer is on

                              //window procedure of the main window
LRESULT CALLBACK MsgProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

                              //log a failed D3D call with the line of the original source (__LINE__, set by
                              // #line before each use; it gives original line - 1 to the #endif after it)
                              // and return I3DERR_GENERIC
#define CHECK_D3D(hr) if(FAILED(hr)){\
   dbgPrintf("!! Error detected: %s, File: %s, Line: %i !!", DXGetErrorString8(hr), __FILE__, __LINE__);\
   return I3DERR_GENERIC;\
}


//----------------------------

// LS3DF 0x1006bf80
IGraph::IGraph(){
   m_InitIsOK = false;
   memset(&m_InitDesc, 0, sizeof(m_InitDesc));
   memset(&m_D3DViewPort8, 0, sizeof(m_D3DViewPort8));
   m_MainHWnd = NULL;
   m_ChildHWnd = NULL;
   m_pD3D8 = NULL;
   m_pD3DDevice8 = NULL;
   m_MaxTextureWidth = 0;
   m_MaxTextureHeight = 0;
   m_TransVS = 0;
   m_AppName = "LS3D";
   memset(&m_D3DPresentParams, 0, sizeof(m_D3DPresentParams));
   memset(m_KeyboardData, 0, sizeof(m_KeyboardData));
   memset(m_OldKeyboardData, 0, sizeof(m_OldKeyboardData));
   memset(m_ReadKeysBuffer, 0, sizeof(m_ReadKeysBuffer));
   memset(&m_MouseData, 0, sizeof(m_MouseData));
   memset(&m_GlobalComplVBStr, 0, sizeof(m_GlobalComplVBStr));
   m_RenderPropsStateBlock = 0;
   m_pDI8 = NULL;
   m_pDIKeyboard8 = NULL;
   m_KeyboardInitIsOK = false;
   m_pDIMouse8 = NULL;
   m_MouseInitIsOK = false;
   m_MousePos.y = 0;
   m_MousePos.x = 0;
   m_MouseMode = 0xffffffff;
   m_LeftHandedMouse = false;
   m_VBCurr = 0;
   m_IBufferCurr = 0;
   memset(&m_GlobalComplIBStr, 0, sizeof(m_GlobalComplIBStr));
   m_AlphaRefValue = 32;
   m_CachedTextureList.reserve(0x1000);
   m_UncachedTextureList.reserve(0x1000);
   CoInitialize(NULL);
   InitializeCriticalSection(&m_TextureManagerCriticalSection);
}

//----------------------------

// LS3DF 0x1006c1a0
IGraph::~IGraph(){
   if(m_InitIsOK)
      dbgPrintf("!! WARNING  IGraph was initialised, but not closed");
   ClipCursor(NULL);
   DeleteCriticalSection(&m_TextureManagerCriticalSection);
}

//----------------------------

// LS3DF 0x1006c1d0
IShow *IGraph::CreateIShow(){
   IShow *show = new IShow;
   if(!show)
      return NULL;
   return show;
}

//----------------------------

// LS3DF 0x1006c230
ITexture *IGraph::CreateITexture(){
   ITexture *tex = new ITexture;
   if(!tex)
      return NULL;
   tex->uid = ++m_TextureUID;
   if(m_TextureUID >= 0x7fff)
      m_TextureUID = 0;
   return tex;
}

//----------------------------
                              //full name of the file 'name': 'name' itself if it has a folder and exists, else
                              // the first folder of 'list' (from the end) that has the file; the folder found
                              // last is tried first; empty if the file is not found
C_string m_SearchFullNameInList(C_list<char*> *list, const char *name);

//----------------------------

// LS3DF 0x1006c2c0
LS3D_RESULT IGraph::CreateITexture(char *name, char *alpha_name, unsigned int flags, ITexture **tex){
   *tex = NULL;
   if(alpha_name)
      if(*alpha_name)
         flags |= ITC_USE_ALPHA;
   if(!(flags&(ITC_MEM_IMAGE|ITC_NOT_SHARED))){
      if(!name || !*name)
         return I3DERR_INVALIDPARAMS;
                              //share a texture made with the same names and flags
      for(int i = m_CachedTextureList.size(); i; ){
         ITexture *cached = m_CachedTextureList[--i];
         if(cached->create_flags != flags)
            continue;
         if(stricmp(cached->title, name) || ((flags&ITC_USE_ALPHA) && stricmp(cached->alpha_title, alpha_name)))
            continue;
         cached->AddRef();
         *tex = cached;
         return I3D_OK;
      }
   }
   ITexture *new_tex = CreateITexture();
   if(!new_tex)
      return I3DERR_OUTOFMEM;
                              //files not found are looked for in "Maps\"
   C_string full_name;
   if(name && !(flags&ITC_MEM_IMAGE)){
      full_name = m_SearchFullNameInList(&m_MapsList, name);
      if(!full_name.Size()){
         full_name = "Maps\\";
         full_name += name;
      }
   }
   C_string full_alpha_name;
   if(alpha_name && strlen(alpha_name)){
      full_alpha_name = m_SearchFullNameInList(&m_MapsList, alpha_name);
      if(!full_alpha_name.Size()){
         full_alpha_name = "Maps\\";
         full_alpha_name += alpha_name;
      }
   }
   const char *alpha_file = ((flags&ITC_USE_ALPHA) && full_alpha_name.Size() > 0) ?
      &full_alpha_name[0] : NULL;
   const char *file = !(flags&ITC_MEM_IMAGE) ? &full_name[0] : name;
   LS3D_RESULT ir = new_tex->Create(file, alpha_file, flags, 0, 0, 0);
   if(I3D_FAIL(ir)){
      new_tex->Release();
      *tex = NULL;
      return ir;
   }
   *tex = new_tex;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1006c7c0
bool IGraph::SetTexture(ITexture *tex){
   if(!tex)
      return (m_pD3DDevice8->SetTexture(0, NULL) >= 0) ? true : false;
   IDirect3DTexture8 *d3d_tex = tex->d3d_texture;
   return (m_pD3DDevice8->SetTexture(0, d3d_tex) >= 0) ? true : false;
}

//----------------------------

// LS3DF 0x1006c800
void *IGraph::GetMainHWND(){
   return m_MainHWnd;
}

//----------------------------

// LS3DF 0x1006c810
void *IGraph::GetChildHWND(){
   return m_ChildHWnd;
}

//----------------------------

// LS3DF 0x1006c820
void IGraph::SetAppName(const char *name){
   if(strcmp(m_AppName, name)){
      m_AppName = name;
      SetWindowText(m_MainHWnd, m_AppName);
   }
}

//----------------------------

// LS3DF 0x1006c8b0
void __cdecl IGraph::SetAppNameDebug(const char *format, ...){
   char buf[252];
   va_list va;
   va_start(va, format);
   vsprintf(buf, format, va);
   SetAppName(buf);
}

//----------------------------

// LS3DF 0x1006c8f0
const char *IGraph::GetAppName(){
   return m_AppName;
}

//----------------------------

// LS3DF 0x1006c910
bool IGraph::AddDlgHWND(void *hwnd){
   if(!hwnd)
      return false;
   m_DlgHWndList.push_back(hwnd);
   return true;
}

//----------------------------

// LS3DF 0x1006c9a0
bool IGraph::DeleteDlgHWND(void *hwnd){
   return m_DlgHWndList.fast_pop(hwnd);
}

//----------------------------

                              //handle all waiting window messages; while sleeping (window inactive) wait for
                              // messages instead of returning
// LS3DF 0x1006ca40
void IGraph::ProcessWinMessages(){
   MSG msg;
   while(true){
      if(!PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)){
         if(!m_Sleeping || m_DisableSleeping)
            return;
         Sleep(1);
         continue;
      }
      int i;
      for(i = 0; i < m_DlgHWndList.size(); i++){
         if(IsDialogMessage((HWND)m_DlgHWndList[i], &msg))
            break;
      }
                              //characters for GetBufferedKey (lParam bit 31 set = key released)
      if(msg.message == WM_CHAR && !(msg.lParam&0x80000000)){
         for(int j = 1; j < 32; j++){
            if(!m_KeyBuffer[j]){
               m_KeyBuffer[j] = msg.wParam;
               break;
            }
         }
      }
      if(m_KeyFlags&IGKEYB_BUFFERED){
         if(msg.message == WM_KEYDOWN){
            switch(msg.wParam){
            case VK_LEFT: m_BufDIKey = DIK_LEFT; m_WmCharacter = 0; break;
            case VK_RIGHT: m_BufDIKey = DIK_RIGHT; m_WmCharacter = 0; break;
            case VK_UP: m_BufDIKey = DIK_UP; m_WmCharacter = 0; break;
            case VK_DOWN: m_BufDIKey = DIK_DOWN; m_WmCharacter = 0; break;
            }
         }else
         if(msg.message == WM_CHAR && !(msg.lParam&0x80000000)){
            switch(msg.wParam){
            case 8: m_BufDIKey = DIK_BACK; m_WmCharacter = 8; break;
            case 9: m_BufDIKey = DIK_TAB; m_WmCharacter = 9; break;
            case 0x1b: m_BufDIKey = DIK_ESCAPE; m_WmCharacter = 0x1b; break;
            default:
               {
                  int vk = VkKeyScan((char)msg.wParam);
                  if((vk&0xffff) == 0xffff){
                     m_BufDIKey = 0;
                     m_WmCharacter = 0;
                  }else{
                     m_BufDIKey = MapVirtualKey(vk&0xff, 0);
                     m_WmCharacter = msg.wParam;
                  }
               }
            }
         }
      }
      if(i == m_DlgHWndList.size()){
         TranslateMessage(&msg);
         DispatchMessage(&msg);
      }
   }
}

//----------------------------

// LS3DF 0x1006cc50
void IGraph::Clear(unsigned int color, float z, unsigned int flags){
   unsigned int d3d_flags = 0;
   if(flags&1)
      d3d_flags = D3DCLEAR_TARGET;
   if(flags&2)
      d3d_flags |= D3DCLEAR_ZBUFFER;
   if(m_HardwareCaps&HWCAPS_STENCIL)
      d3d_flags |= D3DCLEAR_STENCIL;
   m_pD3DDevice8->Clear(0, NULL, d3d_flags, color, z, 0);
}

//----------------------------

                              //the values of the engine's own state enums are not known (casts)
// LS3DF 0x1006cca0
void IGraph::ResetRenderProps(){
   m_pD3DDevice8->ApplyStateBlock(m_RenderPropsStateBlock);
   m_CurrCullState = D3DCULL_CCW;
   m_CullMode = D3DCULL_CCW;
   m_CurrFogState = FOGSTATE_OFF;
   m_CurrFogType = FOGTYPE_LINEAR;
   m_CurrFogEnd = 300.0f;
   m_CurrFogStart = 0.0f;
   m_CurrFogColor = 0xffffffff;
   m_CurrClipState = CLIPSTATE_ON;
   m_CurrAlphaState = ALPHASTATE_OFF;
   m_CurrBlendState = BLENDSTATE_ALPHA;
   m_CurrColorOp = D3DTOP_MODULATE;
   m_CurrAlphaOp = D3DTOP_MODULATE;
   m_CurrColorOp1 = D3DTOP_DISABLE;
   m_CurrColorOp2 = D3DTOP_DISABLE;
   m_CurrZBias = 0;
   m_CurrZCompare = 1;
   m_CurrAddressU = D3DTADDRESS_WRAP;
   m_CurrAddressV = D3DTADDRESS_WRAP;
   m_CurrVertexFormat = VF_LVERTEX;
}

//----------------------------

// LS3DF 0x1006cd40
void IGraph::SetState(DX_STATE state, unsigned int value){
   switch(state){
   case DXS_ALPHA:
      setNewAlphaState((ALPHA_STATE)value);
      break;
   case DXS_BLEND:
      setNewBlendState((BLEND_STATE)value);
      break;
   case DXS_CLIP:
      setNewClipState((CLIP_STATE)value);
      break;
   case DXS_CULL:
      setNewCullState((D3DCULL)value);
      break;
   case DXS_COLOROP:
      setNewColorOp((D3DTEXTUREOP)value);
      break;
   case DXS_COLOROP1:
      if(m_CurrColorOp1 != value){
         m_CurrColorOp1 = (D3DTEXTUREOP)value;
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLOROP, value);
      }
      break;
   case DXS_COLOROP2:
      if(m_CurrColorOp2 != value){
         m_CurrColorOp2 = (D3DTEXTUREOP)value;
         m_pD3DDevice8->SetTextureStageState(2, D3DTSS_COLOROP, value);
      }
      break;
   case DXS_ALPHAOP:
      setNewAlphaOp((D3DTEXTUREOP)value);
      break;
   case DXS_ZBIAS:
      if(m_CurrZBias != value){
         m_CurrZBias = value;
         m_pD3DDevice8->SetRenderState(D3DRS_ZBIAS, value);
      }
      break;
   case DXS_ADDRESSU:
      if(m_CurrAddressU != value){
         m_CurrAddressU = (D3DTEXTUREADDRESS)value;
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, value);
      }
      break;
   case DXS_ADDRESSV:
      if(m_CurrAddressV != value){
         m_CurrAddressV = (D3DTEXTUREADDRESS)value;
                              //bug of the original (also in LS3D): ADDRESSU instead of ADDRESSV
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, value);
      }
      break;
   case DXS_ALPHAREF:
      m_AlphaRefValue = value;
      m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, value);
      break;
   case DXS_ZCOMPARE:
      if(m_CurrZCompare != value){
         m_CurrZCompare = value;
         m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, value ? D3DCMP_LESSEQUAL : D3DCMP_ALWAYS);
      }
      break;
   case DXS_ZWRITE:
      m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, value ? TRUE : FALSE);
      break;
   case DXS_ZENABLE:
      m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, value ? ZBufferEnable : D3DZB_FALSE);
      break;
   case DXS_CLAMP:
      if(!value){
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
      }else{
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
      }
      break;
   case DXS_FOG:
      if(!value){
         m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
         m_CurrFogState = FOGSTATE_OFF;
      }else{
         m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
         m_CurrFogState = FOGSTATE_ON;
      }
      break;
   }
}

//----------------------------

// LS3DF 0x1006d350
unsigned int IGraph::GetState(DX_STATE state){
   switch(state){
   case DXS_ALPHA: return m_CurrAlphaState;
   case DXS_BLEND: return m_CurrBlendState;
   case DXS_CLIP: return m_CurrClipState;
   case DXS_CULL: return m_CurrCullState;
   case DXS_COLOROP: return m_CurrColorOp;
   case DXS_COLOROP1: return m_CurrColorOp1;
   case DXS_COLOROP2: return m_CurrColorOp2;
   case DXS_ALPHAOP: return m_CurrAlphaOp;
   case DXS_ZBIAS: return m_CurrZBias;
   case DXS_ADDRESSU:
   case DXS_ADDRESSV:
      return m_CurrAddressU;
   case DXS_ALPHAREF: return m_AlphaRefValue;
   case DXS_FOG: return m_CurrFogState;
   case DXS_ZCOMPARE: return m_CurrZCompare;
   case DXS_ZWRITE:
      {
         DWORD value;
         m_pD3DDevice8->GetRenderState(D3DRS_ZWRITEENABLE, &value);
         return value;
      }
   case DXS_ZENABLE:
      {
         DWORD value;
         m_pD3DDevice8->GetRenderState(D3DRS_ZENABLE, &value);
         return value;
      }
   }
   return 0xffffffff;
}

//----------------------------

// LS3DF 0x1006d450
void IGraph::SetWorldMatrix(const S_matrix &m){
   m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&m);
}

//----------------------------

// LS3DF 0x1006d470
void IGraph::BeginScene(){
   if(!m_SceneBegun){
      m_SceneBegun = true;
      m_pD3DDevice8->BeginScene();
   }
}

//----------------------------

// LS3DF 0x1006d4a0
void IGraph::EndScene(){
   m_SceneBegun = false;
   m_pD3DDevice8->EndScene();
}

//----------------------------

// LS3DF 0x1006d4c0
void IGraph::Present(){
   UpdateSoundManagement();
   if(m_ShowFPS){
      ++m_FPSFrameCount;
      if((int)(timeGetTime() - m_FPSTicksBegin) >= 1000){
         m_FPSTicksBegin = timeGetTime();
         m_FPS = m_FPSFrameCount;
         m_FPSFrameCount = 0;
      }
      m_pD3DDevice8->BeginScene();
      char buf[52];
      sprintf(buf, "%i", m_FPS);
      pI3DDriver->DrawText2D(0, 0, buf, 0, 1.0f);
      m_pD3DDevice8->EndScene();
   }
   if(m_InitDesc.flags&IGINIT_TEXTURE_MANAGER){
      EnterCriticalSection(&m_TextureManagerCriticalSection);
      ++m_TotalFrameCounter;
      LeaveCriticalSection(&m_TextureManagerCriticalSection);
   }
   Sleep(0);
   HRESULT hr = m_pD3DDevice8->Present(NULL, NULL, NULL, NULL);
   while(hr == D3DERR_DEVICELOST){
      dbgPrintf("DEVICE LOST - 0");
                              //wait until the device can be reset
      do{
         Sleep(250);
         ProcessWinMessages();
         hr = m_pD3DDevice8->TestCooperativeLevel();
      }while(hr != D3DERR_DEVICENOTRESET);
      dbgPrintf("DEVICE LOST - 1");
      if(I3D_FAIL(ResetDevice(true)))
         hr = D3DERR_DEVICELOST;
      else
      if(m_InitDesc.flags&IGINIT_TEXTURE_MANAGER)
         CreateAllManagedTextures(m_InitDesc.flags);
      dbgPrintf("DEVICE LOST - 2");
   }
}

//----------------------------

// LS3DF 0x1006d640
LS3D_RESULT IGraph::DrawPrimitiveList(PRIMITIVE_TYPE type, unsigned int num_primitives, void *verts,
   LS3D_STREAM_TYPE stream_type){

   if(!num_primitives)
      return I3D_OK;
   D3DPRIMITIVETYPE d3d_type;
   switch(type){
   case PT_LINELIST: d3d_type = D3DPT_LINELIST; break;
   case PT_LINESTRIP: d3d_type = D3DPT_LINESTRIP; break;
   case PT_TRIANGLELIST: d3d_type = D3DPT_TRIANGLELIST; break;
   case PT_TRIANGLESTRIP: d3d_type = D3DPT_TRIANGLESTRIP; break;
   case PT_TRIANGLEFAN: d3d_type = D3DPT_TRIANGLEFAN; break;
   case PT_POINTLIST:
   case PT_UNKNOWN_6:
      d3d_type = D3DPT_POINTLIST;
      break;
   default: return I3DERR_INVALIDPARAMS;
   }
   unsigned int stride;
   switch(stream_type){
   case ST_LVERTEX:
      SetVertexFormat(VF_LVERTEX);
      stride = sizeof(LVERTEX);
      break;
   case ST_TLVERTEX:
      SetVertexFormat(VF_TLVERTEX);
      stride = sizeof(TLVERTEX);
      break;
   default: return I3DERR_INVALIDPARAMS;
   }
   HRESULT hr = m_pD3DDevice8->DrawPrimitiveUP(d3d_type, num_primitives, verts, stride);
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x1006d750
LS3D_RESULT IGraph::DrawIndexedPrimitiveList(PRIMITIVE_TYPE type, unsigned int num_vertices, void *indices,
   unsigned int num_primitives, void *verts, LS3D_STREAM_TYPE stream_type){

   if(!num_primitives)
      return I3D_OK;
   D3DPRIMITIVETYPE d3d_type;
   switch(type){
   case PT_LINELIST: d3d_type = D3DPT_LINELIST; break;
   case PT_LINESTRIP: d3d_type = D3DPT_LINESTRIP; break;
   case PT_TRIANGLELIST: d3d_type = D3DPT_TRIANGLELIST; break;
   case PT_TRIANGLESTRIP: d3d_type = D3DPT_TRIANGLESTRIP; break;
   case PT_TRIANGLEFAN: d3d_type = D3DPT_TRIANGLEFAN; break;
                              //two cases: one with both labels swaps ecx and edx for the constants
   case PT_POINTLIST: d3d_type = D3DPT_POINTLIST; break;
   case PT_UNKNOWN_6: d3d_type = D3DPT_POINTLIST; break;
   default: return I3DERR_INVALIDPARAMS;
   }
   unsigned int stride;
   switch(stream_type){
   case ST_LVERTEX:
      if(m_HardwareCaps&HWCAPS_HW_TRANSFORM){
                              //hardware vertex processing: copy the data into the global buffers and draw from
                              // there; a full buffer starts again at its beginning
                              //bug of the original: the index count is always that of a triangle list
         BYTE *vb_data;
         BYTE *ib_data;
         if(m_VBCurr + num_vertices < GLOBAL_VB_NUM_VERTICES){
            m_GlobalComplVBStr.vb->Lock((m_VBCurr + m_GlobalComplVBStr.base_index) * sizeof(LVERTEX),
               num_vertices * sizeof(LVERTEX), &vb_data, D3DLOCK_NOOVERWRITE);
         }else{
            m_GlobalComplVBStr.vb->Lock(m_GlobalComplVBStr.base_index * sizeof(LVERTEX),
               num_vertices * sizeof(LVERTEX), &vb_data, D3DLOCK_DISCARD);
            m_VBCurr = 0;
         }
         memcpy(vb_data, verts, num_vertices * sizeof(LVERTEX));
         m_GlobalComplVBStr.vb->Unlock();

                              //a local for the index count gives other code
         if(m_IBufferCurr + num_primitives * 3 < GLOBAL_IB_NUM_INDICES){
            m_GlobalComplIBStr.ib->Lock((m_GlobalComplIBStr.base_index + m_IBufferCurr) * sizeof(unsigned short),
               num_primitives * 3 * sizeof(unsigned short), &ib_data, D3DLOCK_NOOVERWRITE);
         }else{
            m_GlobalComplIBStr.ib->Lock(m_GlobalComplIBStr.base_index * sizeof(unsigned short),
               num_primitives * 3 * sizeof(unsigned short), &ib_data, D3DLOCK_DISCARD);
            m_IBufferCurr = 0;
         }
         memcpy(ib_data, indices, num_primitives * 3 * sizeof(unsigned short));
         m_GlobalComplIBStr.ib->Unlock();

         SetVertexFormat(VF_LVERTEX);
         m_pD3DDevice8->SetStreamSource(0, m_GlobalComplVBStr.vb, sizeof(LVERTEX));
         m_pD3DDevice8->SetIndices(m_GlobalComplIBStr.ib, m_GlobalComplVBStr.base_index + m_VBCurr);
         m_pD3DDevice8->DrawIndexedPrimitive(d3d_type, 0, num_vertices, m_GlobalComplIBStr.base_index + m_IBufferCurr,
            num_primitives);
         if(m_VBCurr + num_vertices < GLOBAL_VB_NUM_VERTICES)
            m_VBCurr += num_vertices;
         if(m_IBufferCurr + num_primitives * 3 < GLOBAL_IB_NUM_INDICES)
            m_IBufferCurr += num_primitives * 3;
         return I3D_OK;
      }
      SetVertexFormat(VF_LVERTEX);
      stride = sizeof(LVERTEX);
      break;
   case ST_TLVERTEX:
      SetVertexFormat(VF_TLVERTEX);
      stride = sizeof(TLVERTEX);
      break;
   default: return I3DERR_INVALIDPARAMS;
   }
   HRESULT hr = m_pD3DDevice8->DrawIndexedPrimitiveUP(d3d_type, 0, num_vertices, num_primitives, indices,
      D3DFMT_INDEX16, verts, stride);
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------

                              //invented, never compiled: front-end (IL) size before this place, so that the
                              // header initializer (zero_vec) comes after MsgProc as in LS3DF (docs/layout-matching.md, "padding")
static void LayoutPad(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
}

//----------------------------
// LS3DF 0x1006da60
LRESULT CALLBACK MsgProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam){
   switch(msg){
   case WM_DESTROY:
      PostQuitMessage(0);
      break;

   case WM_CLOSE:
      pGlobalIGraph->Close();
      _exit(0);

   case WM_ACTIVATE:
      if(m_DisableSleeping){
                              //no sleeping: only wake up
         if(!m_Sleeping)
            break;
         pGlobalIGraph->SetAppName(m_OldAppName);
         m_Sleeping = false;
         if(m_pD3DDevice8){
            for(int i = 0; i < NUM_RENDERSTATES; i++){
               int value = renderState[i];
               renderState[i] = -1;
               pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
            }
         }
         if(m_hTextureManager)
            ResumeThread(m_hTextureManager);
      }else{
         int minimized = HIWORD(wparam);
         if(m_InitDesc.flags&IGINIT_SUSPEND_INACTIVE){
            if(minimized){
                              //minimized: sleep
               if(m_Sleeping)
                  break;
               m_OldAppName = m_AppName;
               C_string name = m_AppName + " ..zzZZ";
               pGlobalIGraph->SetAppName(name);
               m_Sleeping = true;
               if(m_hTextureManager)
                  SuspendThread(m_hTextureManager);
            }else
            if(m_Sleeping){
                              //activated: wake up
               if(LOWORD(wparam) == WA_INACTIVE)
                  break;
               pGlobalIGraph->SetAppName(m_OldAppName);
               m_Sleeping = false;
               if(m_pD3DDevice8){
                  for(int i = 0; i < NUM_RENDERSTATES; i++){
                     int value = renderState[i];
                     renderState[i] = -1;
                     pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
                  }
               }
               if(m_hTextureManager)
                  ResumeThread(m_hTextureManager);
            }else{
                              //deactivated: sleep, unless one of our windows got the focus
               if(LOWORD(wparam) != WA_INACTIVE)
                  break;
               HWND foreground = GetForegroundWindow();
               if(IsChild(m_MainHWnd, foreground) || m_MainHWnd == foreground)
                  break;
               m_OldAppName = m_AppName;
               C_string name = m_AppName + " ..zzZZ";
               pGlobalIGraph->SetAppName(name);
               m_Sleeping = true;
               if(m_hTextureManager)
                  SuspendThread(m_hTextureManager);
            }
         }else
         if(m_Sleeping){
                              //without IGINIT_SUSPEND_INACTIVE: wake up
            pGlobalIGraph->SetAppName(m_OldAppName);
            m_Sleeping = false;
            if(m_pD3DDevice8 && I3DIsInit){
               for(int i = 0; i < NUM_RENDERSTATES; i++){
                  int value = renderState[i];
                  renderState[i] = -1;
                  pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
               }
            }
            if(m_hTextureManager)
               ResumeThread(m_hTextureManager);
         }else
         if(m_pD3DDevice8 && I3DIsInit){
                              //set all engine render states again
            for(int i = 0; i < NUM_RENDERSTATES; i++){
               int value = renderState[i];
               renderState[i] = -1;
               pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
            }
         }
      }
      break;

   case WM_ERASEBKGND:
      return 0;

   case WM_SYSKEYDOWN:
   case WM_SYSKEYUP:
                              //no system menu by F10 or Alt
      if(wparam == VK_F10 || (lparam&(KF_ALTDOWN << 16)))
         return 1;
      break;

   case WM_SYSCOMMAND:
                              //no screen saver, no monitor power off
      if((wparam&0xfff0) == SC_SCREENSAVE || (wparam&0xfff0) == SC_MONITORPOWER)
         return 1;
      break;
   }
   return DefWindowProc(hwnd, msg, wparam, lparam);
}

//----------------------------

// LS3DF 0x1006ded0
const char *IGraph::GetFormatName(D3DFORMAT format) const{
#define FORMAT_NAME(f) case f: return #f;
                              //case order as in LS3DF's .data (VC6 writes the strings in reverse order)
   switch(format){
   FORMAT_NAME(D3DFMT_UNKNOWN)
   FORMAT_NAME(D3DFMT_R8G8B8)
   FORMAT_NAME(D3DFMT_R3G3B2)
   FORMAT_NAME(D3DFMT_A8R3G3B2)
   FORMAT_NAME(D3DFMT_X4R4G4B4)
   FORMAT_NAME(D3DFMT_A8P8)
   FORMAT_NAME(D3DFMT_A4L4)
   FORMAT_NAME(D3DFMT_X8L8V8U8)
   FORMAT_NAME(D3DFMT_A8R8G8B8)
   FORMAT_NAME(D3DFMT_X8R8G8B8)
   FORMAT_NAME(D3DFMT_R5G6B5)
   FORMAT_NAME(D3DFMT_X1R5G5B5)
   FORMAT_NAME(D3DFMT_A1R5G5B5)
   FORMAT_NAME(D3DFMT_A4R4G4B4)
   FORMAT_NAME(D3DFMT_A8)
   FORMAT_NAME(D3DFMT_P8)
   FORMAT_NAME(D3DFMT_L8)
   FORMAT_NAME(D3DFMT_A8L8)
   FORMAT_NAME(D3DFMT_V8U8)
   FORMAT_NAME(D3DFMT_L6V5U5)
   FORMAT_NAME(D3DFMT_Q8W8V8U8)
   FORMAT_NAME(D3DFMT_W11V11U10)
   FORMAT_NAME(D3DFMT_D32)
   FORMAT_NAME(D3DFMT_D15S1)
   FORMAT_NAME(D3DFMT_D16_LOCKABLE)
   FORMAT_NAME(D3DFMT_D24X8)
   FORMAT_NAME(D3DFMT_D24X4S4)
   FORMAT_NAME(D3DFMT_V16U16)
   FORMAT_NAME(D3DFMT_D24S8)
   FORMAT_NAME(D3DFMT_D16)
   FORMAT_NAME(D3DFMT_VERTEXDATA)
   FORMAT_NAME(D3DFMT_INDEX16)
   FORMAT_NAME(D3DFMT_DXT1)
   FORMAT_NAME(D3DFMT_INDEX32)
   FORMAT_NAME(D3DFMT_DXT2)
   FORMAT_NAME(D3DFMT_YUY2)
   FORMAT_NAME(D3DFMT_DXT3)
   FORMAT_NAME(D3DFMT_DXT5)
   FORMAT_NAME(D3DFMT_DXT4)
   FORMAT_NAME(D3DFMT_UYVY)
   FORMAT_NAME(D3DFMT_FORCE_DWORD)
   }
#undef FORMAT_NAME
   return "UNSUPPORTED_FORMAT";
}

//----------------------------

// LS3DF 0x1006e1a0
LS3D_RESULT ResetDevice(bool reset){
   if(m_RenderPropsStateBlock)
      m_pD3DDevice8->DeleteStateBlock(m_RenderPropsStateBlock);
                              //buffers in video memory are lost by Reset
   cVBMan.m_FreeAllVRAMVBuffers();
   cIBMan.m_FreeAllVRAMIBuffers();
   if(m_InitDesc.flags&IGINIT_TEXTURE_MANAGER)
      ReleaseAllManagedTextures();
   HRESULT hr;
   if(reset){
      hr = m_pD3DDevice8->Reset(&m_D3DPresentParams);
#ifndef NO_LINE_DIRECTIVES
#line 1643
#endif
      CHECK_D3D(hr);
      if((m_HardwareCaps&HWCAPS_HW_TRANSFORM) && !m_GlobalComplVBStr.vb){
         if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, 0x18,
            GLOBAL_VB_NUM_VERTICES, m_GlobalComplVBStr, VF_LVERTEX, false))
            dbgPrintf("Error creating Global Vertex Buffer !");
         if(!cIBMan.m_Alloc(D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, GLOBAL_IB_NUM_INDICES, m_GlobalComplIBStr))
            dbgPrintf("Error creating Global Index Buffer !");
      }
                              //set all engine render states again
      if(m_pD3DDevice8){
         for(int i = 0; i < NUM_RENDERSTATES; i++){
            int value = renderState[i];
            renderState[i] = -1;
            pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
         }
      }
   }
                              //vertex shaders: transformed, lit and lit with 2 texture coordinates
   DWORD trans_decl[] = {
      D3DVSD_STREAM(0),
      D3DVSD_REG(D3DVSDE_POSITION, D3DVSDT_FLOAT3),
      D3DVSD_END()
   };
   hr = m_pD3DDevice8->CreateVertexShader(trans_decl, NULL, &m_TransVS, D3DUSAGE_SOFTWAREPROCESSING);
#ifndef NO_LINE_DIRECTIVES
#line 1687
#endif
   CHECK_D3D(hr);
   DWORD lvertex_decl[] = {
      D3DVSD_STREAM(0),
      D3DVSD_REG(D3DVSDE_POSITION, D3DVSDT_FLOAT3),
      D3DVSD_REG(D3DVSDE_DIFFUSE, D3DVSDT_D3DCOLOR),
      D3DVSD_REG(D3DVSDE_TEXCOORD0, D3DVSDT_FLOAT2),
      D3DVSD_END()
   };
   hr = m_pD3DDevice8->CreateVertexShader(lvertex_decl, NULL, &m_LVertexVS, (m_HardwareCaps&HWCAPS_HW_TRANSFORM) ? 0 :
      D3DUSAGE_SOFTWAREPROCESSING);
#ifndef NO_LINE_DIRECTIVES
#line 1696
#endif
   CHECK_D3D(hr);
   DWORD lvertex2_decl[] = {
      D3DVSD_STREAM(0),
      D3DVSD_REG(D3DVSDE_POSITION, D3DVSDT_FLOAT3),
      D3DVSD_REG(D3DVSDE_DIFFUSE, D3DVSDT_D3DCOLOR),
      D3DVSD_REG(D3DVSDE_TEXCOORD0, D3DVSDT_FLOAT2),
      D3DVSD_REG(D3DVSDE_TEXCOORD1, D3DVSDT_FLOAT2),
      D3DVSD_END()
   };
   hr = m_pD3DDevice8->CreateVertexShader(lvertex2_decl, NULL, &m_LVertex2VS, (m_HardwareCaps&HWCAPS_HW_TRANSFORM) ? 0 :
      D3DUSAGE_SOFTWAREPROCESSING);
#ifndef NO_LINE_DIRECTIVES
#line 1706
#endif
   CHECK_D3D(hr);
                              //default render states, kept in m_RenderPropsStateBlock (IGraph::ResetRenderProps)
   m_pD3DDevice8->BeginStateBlock();
   m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, 0xff00ffff);
   m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
   m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
   m_pD3DDevice8->SetRenderState(D3DRS_FOGEND, FloatAsInt(300.0f));
   m_pD3DDevice8->SetRenderState(D3DRS_FOGSTART, FloatAsInt(0.0f));
   m_pD3DDevice8->SetRenderState(D3DRS_FOGCOLOR, 0xffffffff);
   m_pD3DDevice8->SetRenderState(FOG_MODE_STATE, D3DFOG_LINEAR);
   m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, TRUE);
   m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
   m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
   m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
   m_pD3DDevice8->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
   m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
   m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
   m_pD3DDevice8->SetRenderState(D3DRS_ZBIAS, 0);
   m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetRenderState(D3DRS_LIGHTING, FALSE);
   m_pD3DDevice8->SetRenderState(D3DRS_NORMALIZENORMALS, FALSE);
   m_pD3DDevice8->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
   m_pD3DDevice8->SetRenderState(D3DRS_COLORVERTEX, TRUE);
   m_pD3DDevice8->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
   m_pD3DDevice8->SetRenderState(D3DRS_STENCILENABLE, FALSE);
   m_pD3DDevice8->SetVertexShader(m_LVertexVS);
   m_pD3DDevice8->EndStateBlock(&m_RenderPropsStateBlock);
   m_SceneBegun = false;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1006e740
LS3D_RESULT IGraph::SetViewPort(LS3D_VIEWPORT *vp){
   m_D3DViewPort8 = *(D3DVIEWPORT8*)vp;
   return SUCCEEDED(m_pD3DDevice8->SetViewport(&m_D3DViewPort8)) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x1006e780
LS3D_VIEWPORT *IGraph::GetViewPort(){
   return (LS3D_VIEWPORT*)&m_D3DViewPort8;
}

//----------------------------
                              //check that depth_format works with the adapter and back buffer formats (name
                              // and code as in Insanity3D)
static inline BOOL IsDepthFormatOk(D3DFORMAT depth_format, D3DFORMAT adapter_format, D3DFORMAT back_buffer_format){
   HRESULT hr = m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, adapter_format, D3DUSAGE_DEPTHSTENCIL,
      D3DRTYPE_SURFACE, depth_format);
   if(FAILED(hr))
      return false;
   hr = m_pD3D8->CheckDepthStencilMatch(m_InitDesc.adapter, m_D3DDevType, adapter_format, back_buffer_format,
      depth_format);
   return SUCCEEDED(hr);
}

//----------------------------
                              //qsort order of display modes: width, height, then format (higher first); defined
                              // before Init: VC6 emits it right after Init, before the copies, as in LS3DF
// LS3DF 0x1006fdc0
static int __cdecl CompareDisplayModes(const void *p1, const void *p2){
   const D3DDISPLAYMODE &m1 = *(const D3DDISPLAYMODE*)p1;
   const D3DDISPLAYMODE &m2 = *(const D3DDISPLAYMODE*)p2;
   if(m1.Width < m2.Width)
      return -1;
   if(m1.Width > m2.Width)
      return 1;
   if(m1.Height < m2.Height)
      return -1;
   if(m1.Height > m2.Height)
      return 1;
   if(m1.Format > m2.Format)
      return -1;
   return (m1.Format < m2.Format);
}

//----------------------------

// LS3DF 0x1006e790
LS3D_RESULT IGraph::Init(IGRAPH_INIT_DESC *desc){
                              //dpnhpast.dll comes with DirectX 8.1
   HMODULE lib = LoadLibrary("dpnhpast.dll");
   if(!lib){
      dbgPrintf("ERROR! DirectX version is lower 8.1 !");
      return I3DERR_UNSUPPORTED;
   }
   FreeLibrary(lib);
   if(!desc)
      return I3DERR_INVALIDPARAMS;
   m_InitDesc = *desc;
   Close();
   memset(&volumeStats, 0, sizeof(volumeStats));

   WNDCLASSEX wc;
   wc.cbSize = sizeof(wc);
   wc.style = CS_CLASSDC;
   wc.lpfnWndProc = MsgProc;
   wc.cbClsExtra = 0;
   wc.cbWndExtra = 0;
   wc.hInstance = m_InitDesc.hinstance;
   wc.hIcon = NULL;
   wc.hCursor = LoadCursor(NULL, IDC_ARROW);
   wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
   wc.lpszMenuName = NULL;
   wc.lpszClassName = "LS3D";
   wc.hIconSm = NULL;
   if(!RegisterClassEx(&wc)){
      dbgPrintf("IGraph::Init() - Error register window class !!");
      return I3DERR_GENERIC;
   }
   if(m_InitDesc.flags&IGINIT_FULLSCREEN){
      m_InitDesc.flags &= ~IGINIT_CHILD_WINDOW;
      SetRect(&m_InitDesc.child_rect, 0, 0, 0, 0);
      m_InitDesc.pos_x = 0;
      m_InitDesc.pos_y = 0;
      m_InitDesc.flags &= ~IGINIT_MENU;
      m_InitDesc.menu = NULL;
      m_MainHWnd = CreateWindowEx(WS_EX_TOPMOST, "LS3D", "LS3D engine", WS_VISIBLE, m_InitDesc.pos_x, m_InitDesc.pos_y,
         m_InitDesc.size_x, m_InitDesc.size_y, GetDesktopWindow(), m_InitDesc.menu, wc.hInstance, NULL);
      if(!m_MainHWnd)
         return I3DERR_GENERIC;
      UpdateWindow(m_MainHWnd);
   }else{
                              //window size from the client size
      int frame_x = GetSystemMetrics(SM_CXFIXEDFRAME);
      int frame_y = GetSystemMetrics(SM_CYFIXEDFRAME);
      int caption = GetSystemMetrics(SM_CYCAPTION);
      int menu = 0;
      if(m_InitDesc.flags&IGINIT_MENU){
         if(!m_InitDesc.menu){
            HMODULE module = GetModuleHandle("LS3D.DLL");
            m_InitDesc.menu = LoadMenu(module, MAKEINTRESOURCE(123));
         }
         menu = GetSystemMetrics(SM_CYMENU);
      }
                              //window position and size (right, bottom = size)
      RECT rc;
      rc.left = m_InitDesc.pos_x - frame_x;
      rc.top = m_InitDesc.pos_y - menu - caption - frame_y;
      rc.right = m_InitDesc.size_x + frame_x * 2;
      rc.bottom = m_InitDesc.size_y + frame_y * 2 + menu + caption;
      m_MainHWnd = CreateWindowEx(0, "LS3D", "LS3D engine", WS_POPUP | WS_VISIBLE | WS_CAPTION | WS_SYSMENU |
         WS_MINIMIZEBOX, rc.left, rc.top, rc.right, rc.bottom, GetDesktopWindow(), m_InitDesc.menu, wc.hInstance,
         NULL);
      if(!m_MainHWnd){
         dbgPrintf("IGraph::Init() - Error create m_MainHWnd !!");
         return I3DERR_GENERIC;
      }
      UpdateWindow(m_MainHWnd);
      if(m_InitDesc.flags&IGINIT_CHILD_WINDOW){
         m_ChildHWnd = CreateWindowEx(0, "LS3D", "LS3D engine", WS_CHILD | WS_VISIBLE, m_InitDesc.child_rect.left,
            m_InitDesc.child_rect.top, m_InitDesc.child_rect.right, m_InitDesc.child_rect.bottom, m_MainHWnd, NULL,
            wc.hInstance, NULL);
         if(!m_ChildHWnd){
            dbgPrintf("IGraph::Init() - Error create m_ChildHWnd !!");
            return I3DERR_GENERIC;
         }
         UpdateWindow(m_ChildHWnd);
      }
   }
   SetFocus(m_MainHWnd);
   m_pD3D8 = Direct3DCreate8(D3D_SDK_VERSION);
   if(!m_pD3D8){
      dbgPrintf("IGraph::Init() - Error create D3D8 object !!");
      return I3DERR_GENERIC;
   }
                              //all display modes (without refresh rates) and their formats
   D3DDISPLAYMODE mode;
   int i;
   for(i = m_pD3D8->GetAdapterModeCount(m_InitDesc.adapter); i--; ){
      m_pD3D8->EnumAdapterModes(m_InitDesc.adapter, i, &mode);
      bool found = false;
      for(int j = m_AdapterModeList.size(); j--; ){
         const D3DDISPLAYMODE &m = m_AdapterModeList[j];
         if(mode.Width == m.Width && mode.Height == m.Height && mode.Format == m.Format){
            found = true;
            break;
         }
      }
      if(!found){
         mode.RefreshRate = 0;
         m_AdapterModeList.push_back(mode);
      }
      found = false;
      for(j = m_AdapterFormatList.size(); j--; ){
         if(mode.Format == m_AdapterFormatList[j]){
            found = true;
            break;
         }
      }
      if(!found)
         m_AdapterFormatList.push_back(mode.Format);
   }
   qsort(m_AdapterModeList.begin(), m_AdapterModeList.size(), sizeof(D3DDISPLAYMODE), CompareDisplayModes);

   _p_info cpu_info;
   memset(&cpu_info, 0, sizeof(cpu_info));
   _cpuid(&cpu_info);
   OSVERSIONINFOEX os_info;
   memset(&os_info, 0, sizeof(os_info));
   os_info.dwOSVersionInfoSize = sizeof(os_info);
   GetVersionEx((OSVERSIONINFO*)&os_info);
   char os_name[52];
   strcpy(os_name, "Windows ??");
   switch(os_info.dwMajorVersion){
   case 5:
      switch(os_info.dwMinorVersion){
      case 1: strcpy(os_name, "Windows XP"); break;
      case 0: strcpy(os_name, "Windows 2000"); break;
      }
      break;
   case 4:
      if(os_info.dwMinorVersion)
         strcpy(os_name, "Windows 9x/ME");
      else
         strcpy(os_name, "Windows NT 4.0");
      break;
   case 3:
      switch(os_info.dwMinorVersion){
      case 1: strcpy(os_name, "Windows 3.1"); break;
      case 0: strcpy(os_name, "Windows NT 3.0"); break;
      }
      break;
   }
   dbgPrintf("\nDetected OS: %s ver. %i.%i.%i %s", os_name, os_info.dwMajorVersion, os_info.dwMinorVersion,
      LOWORD(os_info.dwBuildNumber), os_info.szCSDVersion);
   dbgPrintf("Detected CPU: %s, %s %iMHz, family:%i, model:%i, stepping:%i", cpu_info.v_name, cpu_info.model_name,
      GetCpuSpeed(), cpu_info.family, cpu_info.model, cpu_info.stepping);
   dbgPrintf("This DLL uses standard x87 math");
   if(m_InitDesc.flags&IGINIT_VERBOSE){
      dbgPrintf("All usable display modes:");
      for(i = m_AdapterModeList.size(); i--; ){
         D3DDISPLAYMODE m = m_AdapterModeList[i];
         dbgPrintf("   Width: %4i, Height: %4i, Format: %s", m.Width, m.Height, GetFormatName(m.Format));
      }
      dbgPrintf("");
   }
   HRESULT hr = m_pD3D8->GetAdapterDisplayMode(m_InitDesc.adapter, &mode);
#ifndef NO_LINE_DIRECTIVES
#line 2136
#endif
   CHECK_D3D(hr);
   D3DADAPTER_IDENTIFIER8 id;
   hr = m_pD3D8->GetAdapterIdentifier(m_InitDesc.adapter, D3DENUM_NO_WHQL_LEVEL, &id);
#ifndef NO_LINE_DIRECTIVES
#line 2140
#endif
   CHECK_D3D(hr);
   dbgPrintf("Current display mode: %ix%i, %iHz, format: %s \n", mode.Width, mode.Height, mode.RefreshRate,
      GetFormatName(mode.Format));
   dbgPrintf("Using adapter number: %i", m_InitDesc.adapter);
   dbgPrintf("              Driver: %s", id.Driver);
   dbgPrintf("         Description: %s", id.Description);
   dbgPrintf("      Driver version: %d.%02d.%02d.%04d", HIWORD(id.DriverVersion.HighPart),
      LOWORD(id.DriverVersion.HighPart), HIWORD(id.DriverVersion.LowPart), LOWORD(id.DriverVersion.LowPart));
   dbgPrintf("           Vendor ID: %lX", id.VendorId);
   dbgPrintf("           Device ID: %lX", id.DeviceId);
   dbgPrintf("           SubSys ID: %lX", id.SubSysId);
   dbgPrintf("            Revision: %lX", id.Revision);
   dbgPrintGuid(&id.DeviceIdentifier);
   dbgPrintf("");
   D3DCAPS8 caps;
   hr = m_pD3D8->GetDeviceCaps(m_InitDesc.adapter, m_D3DDevType, &caps);
#ifndef NO_LINE_DIRECTIVES
#line 2166
#endif
   CHECK_D3D(hr);
                              //known problems of some devices
   if(m_InitDesc.flags&IGINIT_UNKNOWN_8000)
      m_ProblemFlags |= IGPROB_ALWAYS_CLIP;
   if(caps.MaxSimultaneousTextures < 2){
      m_ProblemFlags |= IGPROB_ALWAYS_CLIP | IGPROB_NO_MODULATE2X | IGPROB_NO_DXT;
      m_InitDesc.flags |= IGINIT_MULTIPASS;
   }
   if(caps.MaxTextureWidth == 256){
      m_ProblemFlags |= IGPROB_NO_MODULATE2X | IGPROB_NO_DXT;
      m_InitDesc.flags |= IGINIT_MULTIPASS;
   }
   if(id.VendorId == 0x121a){ //3dfx
      if(id.DeviceId == 9)
         m_ProblemFlags |= IGPROB_NO_DXT;
   }else
   if(id.VendorId == 0x5333){ //S3
      if(id.DeviceId == 0x8a22 || id.DeviceId == 0x8c10){
         m_ProblemFlags |= IGPROB_NO_MODULATE2X | IGPROB_NO_DXT | IGPROB_NO_BLEND_FACTOR | IGPROB_NO_BLEND_CURRENT;
         m_InitDesc.flags |= IGINIT_MULTIPASS;
      }
   }else
   if(id.VendorId == 0x102b){ //Matrox
      if(id.DeviceId == 0x521 || id.DeviceId == 0x520 || id.DeviceId == 0x1000 || id.DeviceId == 0x1001 ||
         id.DeviceId == 0x51f || id.DeviceId == 0x51b || id.DeviceId == 0x51a || id.DeviceId == 0x519){
         m_ProblemFlags |= IGPROB_ALWAYS_CLIP | IGPROB_NO_MODULATE2X | IGPROB_NO_DXT | IGPROB_NO_FOG;
         m_InitDesc.flags |= IGINIT_MULTIPASS;
      }
      if(id.DeviceId == 0x2527)
         m_ProblemFlags |= IGPROB_ALWAYS_CLIP;
   }else
   if(id.VendorId == 0x1002)  //ATI
      m_ProblemFlags |= IGPROB_ALWAYS_CLIP | IGPROB_DIV_BY_4;
   if((m_InitDesc.flags&IGINIT_HW_TRANSFORM) && (caps.DevCaps&D3DDEVCAPS_HWTRANSFORMANDLIGHT)){
      m_HardwareCaps |= HWCAPS_HW_TRANSFORM;
      dbgPrintf("Using HARDWARE T&L.");
   }
   if(m_InitDesc.flags&IGINIT_MULTIPASS)
      dbgPrintf("Using MULTIPASS rendering.");
   else{
      m_HardwareCaps |= HWCAPS_SINGLEPASS;
      dbgPrintf("Using SINGLEPASS rendering.");
   }
   if(!(m_HardwareCaps&HWCAPS_SINGLEPASS) && (m_HardwareCaps&HWCAPS_HW_TRANSFORM)){
      dbgPrintf("\nWARNING ! HARDWARE TRANSFORMATIONS and MULTIPASS cannot be set simultaneously !!! "
         "Forcing software transformations !\n");
      m_HardwareCaps &= ~HWCAPS_HW_TRANSFORM;
   }
   if((caps.TextureOpCaps&D3DTEXOPCAPS_MODULATE2X) && !(m_ProblemFlags&IGPROB_NO_MODULATE2X))
      m_Modulate2X = D3DTOP_MODULATE2X;
   else{
      m_Modulate2X = D3DTOP_MODULATE;
      Float128 = 255.0f;
   }
   if(!(caps.TextureOpCaps&D3DTEXOPCAPS_BLENDCURRENTALPHA))
      m_ProblemFlags |= IGPROB_NO_BLEND_CURRENT;
   if(!(caps.TextureOpCaps&D3DTEXOPCAPS_BLENDFACTORALPHA))
      m_ProblemFlags |= IGPROB_NO_BLEND_FACTOR;
   if(!(caps.TextureOpCaps&D3DTEXOPCAPS_ADD))
      m_ProblemFlags |= IGPROB_NO_ADD;
   m_MaxTextureWidth = caps.MaxTextureWidth;
   m_MaxTextureHeight = caps.MaxTextureHeight;

   memset(&m_D3DPresentParams, 0, sizeof(m_D3DPresentParams));
   if(!(m_InitDesc.flags&IGINIT_FULLSCREEN)){
      m_D3DPresentParams.Windowed = TRUE;
      m_D3DPresentParams.BackBufferFormat = mode.Format;
      if(mode.Format == D3DFMT_R5G6B5 || mode.Format == D3DFMT_X1R5G5B5 || mode.Format == D3DFMT_A1R5G5B5)
         m_InitDesc.bpp = 16;
      if(mode.Format == D3DFMT_R8G8B8 || mode.Format == D3DFMT_X8R8G8B8 || mode.Format == D3DFMT_A8R8G8B8)
         m_InitDesc.bpp = 32;
      if(m_InitDesc.flags&IGINIT_CHILD_WINDOW)
         m_D3DPresentParams.hDeviceWindow = m_ChildHWnd;
      else
         m_D3DPresentParams.hDeviceWindow = m_MainHWnd;
   }else{
      m_D3DPresentParams.FullScreen_RefreshRateInHz = m_InitDesc.refresh_rate;
      m_D3DPresentParams.FullScreen_PresentationInterval = (m_InitDesc.flags&IGINIT_VSYNC) ?
         D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
      m_D3DPresentParams.BackBufferWidth = m_InitDesc.size_x;
      m_D3DPresentParams.BackBufferHeight = m_InitDesc.size_y;
      m_D3DPresentParams.BackBufferCount = (m_InitDesc.flags&IGINIT_TRIPLEBUFFER) ? 2 : 1;
                              //a screen mode of the wanted size and bit depth
      for(i = m_AdapterModeList.size(); i--; ){
         const D3DDISPLAYMODE &m = m_AdapterModeList[i];
         if(m.Width == m_InitDesc.size_x && m.Height == m_InitDesc.size_y &&
            ((m_InitDesc.bpp == 16 && (m.Format == D3DFMT_R5G6B5 || m.Format == D3DFMT_X1R5G5B5 ||
            m.Format == D3DFMT_A1R5G5B5)) ||
            (m_InitDesc.bpp == 32 && (m.Format == D3DFMT_R8G8B8 || m.Format == D3DFMT_X8R8G8B8 ||
            m.Format == D3DFMT_A8R8G8B8)))){
            m_D3DPresentParams.BackBufferFormat = m_AdapterModeList[i].Format;
            break;
         }
      }
      if(!m_D3DPresentParams.BackBufferFormat){
         dbgPrintf("IGraph::Init() - Error. Useful BackBuffer format not found !!");
         return I3DERR_GENERIC;
      }
   }
                              //depth buffer format, the best one first
   m_D3DPresentParams.EnableAutoDepthStencil = TRUE;
   D3DFORMAT depth_formats_16[4] = { D3DFMT_D15S1, D3DFMT_D16, D3DFMT_D24X8, D3DFMT_D32 };
   D3DFORMAT depth_formats_32[4] = { D3DFMT_D24X4S4, D3DFMT_D24S8, D3DFMT_D24X8, D3DFMT_D32 };
   D3DFORMAT *depth_formats = (m_InitDesc.bpp == 16) ? depth_formats_16 : depth_formats_32;
   for(i = 4; i--; ){
      if(IsDepthFormatOk(depth_formats[i], m_D3DPresentParams.BackBufferFormat,
         m_D3DPresentParams.BackBufferFormat)){
         m_D3DPresentParams.AutoDepthStencilFormat = depth_formats[i];
         break;
      }
   }
   if(m_InitDesc.flags&IGINIT_LOCKABLE_ZBUFFER)
      m_D3DPresentParams.AutoDepthStencilFormat = D3DFMT_D16_LOCKABLE;
   else{
      if(!m_D3DPresentParams.AutoDepthStencilFormat){
         dbgPrintf("IGraph::Init() - Error. Useful Z-Buffer format not found !!");
         return I3DERR_GENERIC;
      }
                              //formats with stencil bits
      if(m_D3DPresentParams.AutoDepthStencilFormat == D3DFMT_D15S1 ||
         m_D3DPresentParams.AutoDepthStencilFormat == D3DFMT_D24X4S4 ||
         m_D3DPresentParams.AutoDepthStencilFormat == D3DFMT_D24S8)
         m_HardwareCaps |= HWCAPS_STENCIL;
   }
                              //full scene antialiasing
   D3DMULTISAMPLE_TYPE multisample = D3DMULTISAMPLE_NONE;
   D3DSWAPEFFECT swap_effect = D3DSWAPEFFECT_FLIP;
   if(m_InitDesc.flags&(IGINIT_FSAA_2 | IGINIT_FSAA_4)){
      if(m_InitDesc.flags&IGINIT_FSAA_2){
         if(m_InitDesc.flags&IGINIT_VERBOSE)
            dbgPrintf("Trying to use 2 samples Full Scene AntiAliasing ...");
         multisample = D3DMULTISAMPLE_2_SAMPLES;
      }else{
         if(m_InitDesc.flags&IGINIT_VERBOSE)
            dbgPrintf("Trying to use 4 samples Full Scene AntiAliasing ...");
         multisample = D3DMULTISAMPLE_4_SAMPLES;
      }
      if(SUCCEEDED(m_pD3D8->CheckDeviceMultiSampleType(m_InitDesc.adapter, D3DDEVTYPE_HAL,
         m_D3DPresentParams.BackBufferFormat, m_D3DPresentParams.Windowed, multisample))){
         if(m_InitDesc.flags&IGINIT_VERBOSE)
            dbgPrintf("OK... FSAA enabled.\n");
         swap_effect = D3DSWAPEFFECT_DISCARD;
      }else{
         if(m_InitDesc.flags&IGINIT_VERBOSE)
            dbgPrintf("ERROR... cannot use FSAA with current backbuffer format !\n");
         m_InitDesc.flags &= ~(IGINIT_FSAA_2 | IGINIT_FSAA_4);
         multisample = D3DMULTISAMPLE_NONE;
      }
   }
   m_D3DPresentParams.SwapEffect = swap_effect;
   m_D3DPresentParams.MultiSampleType = multisample;
   if(m_D3DPresentParams.Windowed){
      int size_y = (m_InitDesc.flags&IGINIT_CHILD_WINDOW) ? m_InitDesc.child_rect.bottom : m_InitDesc.size_y;
      int size_x = (m_InitDesc.flags&IGINIT_CHILD_WINDOW) ? m_InitDesc.child_rect.right : m_InitDesc.size_x;
      dbgPrintf("Trying to create device with WINDOWED mode: %ix%i, %iHz, BackFormat: %s, DepthFormat: %s", size_x,
         size_y, mode.RefreshRate, GetFormatName(m_D3DPresentParams.BackBufferFormat),
         GetFormatName(m_D3DPresentParams.AutoDepthStencilFormat));
   }else{
      dbgPrintf("Trying to create device with FULLSCREEN mode: %ix%i, %iHz, BackFormat: %s, DepthFormat: %s",
         m_D3DPresentParams.BackBufferWidth, m_D3DPresentParams.BackBufferHeight,
         m_D3DPresentParams.FullScreen_RefreshRateInHz, GetFormatName(m_D3DPresentParams.BackBufferFormat),
         GetFormatName(m_D3DPresentParams.AutoDepthStencilFormat));
   }
   if(m_InitDesc.flags&IGINIT_REF_DEVICE){
      dbgPrintf("\nIGraph::Init() - Warning. SLOW REFERENCE RASTERIZER used !!\n");
      m_D3DDevType = D3DDEVTYPE_REF;
   }
   hr = m_pD3D8->CreateDevice(m_InitDesc.adapter, m_D3DDevType, m_MainHWnd, ((m_HardwareCaps&HWCAPS_HW_TRANSFORM) ?
      D3DCREATE_MIXED_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING) | D3DCREATE_MULTITHREADED,
      &m_D3DPresentParams, &m_pD3DDevice8);
#ifndef NO_LINE_DIRECTIVES
#line 2546
#endif
   CHECK_D3D(hr);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MIPFILTER, D3DTEXF_POINT);
   m_pD3DDevice8->SetRenderState(D3DRS_DITHERENABLE, TRUE);
   m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
   if(m_InitDesc.flags&(IGINIT_FSAA_2 | IGINIT_FSAA_4))
      m_pD3DDevice8->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
   if(!(m_HardwareCaps&HWCAPS_HW_TRANSFORM))
      m_pD3DDevice8->SetRenderState(D3DRS_SOFTWAREVERTEXPROCESSING, TRUE);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MIPMAPLODBIAS, FloatAsInt(0.0f));
   m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, m_AlphaRefValue);
   ResetDevice(false);
   hr = m_pD3D8->GetAdapterDisplayMode(m_InitDesc.adapter, &mode);
#ifndef NO_LINE_DIRECTIVES
#line 2582
#endif
   CHECK_D3D(hr);
   m_D3DViewPort8.X = 0;
   m_D3DViewPort8.Y = 0;
   m_D3DViewPort8.Width = Scrn_sx();
   m_D3DViewPort8.Height = Scrn_sy();
   m_D3DViewPort8.MinZ = 0.0f;
   m_D3DViewPort8.MaxZ = 1.0f;
                              //texture formats
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_R5G6B5)))
      m_TexturePixelFormat = D3DFMT_R5G6B5;
   else
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_X1R5G5B5)))
      m_TexturePixelFormat = D3DFMT_X1R5G5B5;
   else
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_A1R5G5B5)))
      m_TexturePixelFormat = D3DFMT_A1R5G5B5;
   else
      dbgPrintf("IGraph::Init() - Error. Useful 16bit texture format not found !!");
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_R5G6B5)))
      m_TexturePixelFormat = D3DFMT_R5G6B5;
   else
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_X1R5G5B5)))
      m_TexturePixelFormat = D3DFMT_X1R5G5B5;
   else
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_A1R5G5B5)))
      m_TexturePixelFormat = D3DFMT_A1R5G5B5;
   else{
      dbgPrintf("IGraph::Init() - Error. Useful 16bit texture format not found !!");
      return I3DERR_BADTEXTUREFORMAT;
   }
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_A1R5G5B5)))
      m_Alpha1TexturePixelFormat = D3DFMT_A1R5G5B5;
   else{
      dbgPrintf("IGraph::Init() - Error. Useful 1bit Alpha texture format not found !!");
      return I3DERR_BADTEXTUREFORMAT;
   }
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_A4R4G4B4)))
      m_AlphaTexturePixelFormat = D3DFMT_A4R4G4B4;
   else
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_A8R8G8B8)))
      m_AlphaTexturePixelFormat = D3DFMT_A8R8G8B8;
   else{
      dbgPrintf("IGraph::Init() - Error. Useful Alpha texture format not found !!");
      return I3DERR_BADTEXTUREFORMAT;
   }
   if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
      D3DFMT_A8R8G8B8)))
      m_TrueColorTexturePixelFormat = D3DFMT_A8R8G8B8;
   if(!(m_ProblemFlags&IGPROB_NO_DXT)){
      if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
         D3DFMT_DXT1))){
         m_HardwareCaps |= HWCAPS_DXT_TEXTURES;
         m_DXTTexturePixelFormat = D3DFMT_DXT1;
      }
      if(SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, mode.Format, 0, D3DRTYPE_TEXTURE,
         D3DFMT_DXT3))){
         m_HardwareCaps |= HWCAPS_DXT_TEXTURES;
         m_DXTAlphaTexturePixelFormat = D3DFMT_DXT3;
      }
   }
   dbgPrintf("\nMaximum available texture memory ( AGP + VRAM ): %i MB",
      m_pD3DDevice8->GetAvailableTextureMem() >> 20);
   dbgPrintf("\nUsing texture formats:");
   dbgPrintf("   16bit textures: %s", GetFormatName(m_TexturePixelFormat));
   dbgPrintf("   1bit Alpha textures: %s", GetFormatName(m_Alpha1TexturePixelFormat));
   dbgPrintf("   Alpha textures: %s", GetFormatName(m_AlphaTexturePixelFormat));
                              //(D3DFORMAT)-1: not available
   dbgPrintf("   TrueColor textures: %s", GetFormatName((m_TrueColorTexturePixelFormat > 0) ?
      m_TrueColorTexturePixelFormat : (D3DFORMAT)-1));
   dbgPrintf("   DXT1 textures: %s", GetFormatName((m_DXTTexturePixelFormat > 0) ?
      m_DXTTexturePixelFormat : (D3DFORMAT)-1));
   dbgPrintf("   DXT3 textures: %s", GetFormatName((m_DXTAlphaTexturePixelFormat > 0) ?
      m_DXTAlphaTexturePixelFormat : (D3DFORMAT)-1));
   dbgPrintf("\n");
   hr = DirectInput8Create(m_InitDesc.hinstance, DIRECTINPUT_VERSION, IID_IDirectInput8, (void**)&m_pDI8, NULL);
#ifndef NO_LINE_DIRECTIVES
#line 2707
#endif
   CHECK_D3D(hr);
   m_LeftHandedMouse = (GetSystemMetrics(SM_SWAPBUTTON) != 0);
   ResetRenderProps();
   if(m_HardwareCaps&HWCAPS_HW_TRANSFORM){
      if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, 0x18,
         GLOBAL_VB_NUM_VERTICES, m_GlobalComplVBStr, VF_LVERTEX, false))
         dbgPrintf("Error creating Global Vertex Buffer !");
      if(!cIBMan.m_Alloc(D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, GLOBAL_IB_NUM_INDICES, m_GlobalComplIBStr))
         dbgPrintf("Error creating Global Index Buffer !");
   }
   if(caps.Caps2&D3DCAPS2_FULLSCREENGAMMA){
      m_HardwareCaps |= HWCAPS_GAMMA;
      LS3DGAMMARAMP ramp;
      GetGammaRamp(&ramp);
                              //8-bit ramp only if no value is above 0xff
      m_HardwareCaps |= HWCAPS_GAMMA_8BIT;
      for(i = 256; i--; ){
         if(ramp.red[i] > 0xff || ramp.green[i] > 0xff || ramp.blue[i] > 0xff)
            m_HardwareCaps &= ~HWCAPS_GAMMA_8BIT;
      }
   }
   if(m_InitDesc.flags&IGINIT_TEXTURE_MANAGER){
      CreateAllManagedTextures(m_InitDesc.flags);
      m_TextureManagerThreadCanRun = true;
      m_hTextureManager = CreateThread(NULL, 0, TextureManagerProc, NULL, 0, &m_TextureManagerThreadID);
      SetThreadPriority(m_hTextureManager, THREAD_PRIORITY_NORMAL);
   }
   Clear(0, 1.0f, 3);
   Present();
   Clear(0, 1.0f, 3);
   Present();
   m_InitIsOK = true;
   return I3D_OK;
}

//----------------------------


//----------------------------

                              //invented, never compiled: front-end (IL) size before this place, so that the
                              // C_string copies come before IsInit as in LS3DF (docs/layout-matching.md, "padding")
static void LayoutPad2(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
}

//----------------------------
// LS3DF 0x10070180
bool IGraph::IsInit(){
   return m_InitIsOK;
}

//----------------------------

// LS3DF 0x10070190
IGRAPH_INIT_DESC *IGraph::GetInitDesc(){
   return &m_InitDesc;
}

//----------------------------

// LS3DF 0x100701a0
void IGraph::Close(){
   ClipCursor(NULL);
   if((m_InitDesc.flags&IGINIT_TEXTURE_MANAGER) && m_TextureManagerThreadCanRun){
      m_TextureManagerThreadCanRun = false;
      WaitForSingleObject(m_hTextureManager, INFINITE);
      CloseHandle(m_hTextureManager);
   }
   m_LeftHandedMouse = false;
   if(m_GlobalComplVBStr.vb){
      cVBMan.m_Free(m_GlobalComplVBStr);
      m_GlobalComplVBStr.Clear();
   }
   if(m_GlobalComplIBStr.ib){
      cIBMan.m_Free(m_GlobalComplIBStr);
      m_GlobalComplIBStr.Clear();
   }
   cVBMan.m_FreeAllUnusedVBuffers();
   cIBMan.m_FreeAllUnusedIBuffers();
   cVBMan.m_FreeAllVBuffers();
   cIBMan.m_FreeAllIBuffers();
   ClearMapDirs();
                              //textures the application did not release
   if(m_CachedTextureList.size() > 0){
      dbgPrintf("\nWARNING! Releasing unreleased CACHED textures:");
      for(int i = m_CachedTextureList.size(); i; ){
         --i;
         dbgPrintf("   %s, %s, Refs:%i", &m_CachedTextureList[i]->file_name[0],
            &m_CachedTextureList[i]->alpha_file_name[0], m_CachedTextureList[i]->ref);
         while(m_CachedTextureList[i]->Release());
      }
      m_CachedTextureList.clear();
   }
   if(m_UncachedTextureList.size() > 0){
      dbgPrintf("\nWARNING! Releasing unreleased UNCACHED textures:");
      for(int i = m_UncachedTextureList.size(); i; ){
         --i;
         dbgPrintf("   %s, %s, Refs:%i", &m_UncachedTextureList[i]->file_name[0],
            &m_UncachedTextureList[i]->alpha_file_name[0], m_UncachedTextureList[i]->ref);
         while(m_UncachedTextureList[i]->Release());
      }
      m_UncachedTextureList.clear();
   }
   m_DXTTexturePixelFormat = D3DFMT_UNKNOWN;
   m_DXTAlphaTexturePixelFormat = D3DFMT_UNKNOWN;
   m_TexturePixelFormat = D3DFMT_UNKNOWN;
   m_AlphaTexturePixelFormat = D3DFMT_UNKNOWN;
   m_Alpha1TexturePixelFormat = D3DFMT_UNKNOWN;
   m_TrueColorTexturePixelFormat = D3DFMT_UNKNOWN;
   m_AdapterModeList.clear();
   m_AdapterFormatList.clear();
   KeyboardClose();
   MouseClose();
   memset(&m_D3DPresentParams, 0, sizeof(m_D3DPresentParams));
   memset(&m_D3DViewPort8, 0, sizeof(m_D3DViewPort8));
   m_HardwareCaps = 0;
   m_ProblemFlags = 0;
   m_Modulate2X = D3DTOP_MODULATE;
   m_MaxTextureWidth = 0;
   m_MaxTextureHeight = 0;
   if(m_pDI8){
      m_pDI8->Release();
      m_pDI8 = NULL;
   }
   if(m_pD3DDevice8){
      m_pD3DDevice8->DeleteStateBlock(m_RenderPropsStateBlock);
      m_RenderPropsStateBlock = 0;
      if(m_InitDesc.flags&IGINIT_TEXTURE_MANAGER){
         TerminateThread(m_hTextureManager, 0);
         ReleaseAllManagedTextures();
      }
      m_hTextureManager = NULL;
      m_pD3DDevice8->Release();
      m_pD3DDevice8 = NULL;
   }
   if(m_pD3D8){
      m_pD3D8->Release();
      m_pD3D8 = NULL;
      CoUninitialize();
   }
   m_InitIsOK = false;
}

//----------------------------

// LS3DF 0x100704e0
int IGraph::Scrn_sx(){
   return (m_InitDesc.flags&IGINIT_CHILD_WINDOW) ? m_InitDesc.child_rect.right : m_InitDesc.size_x;
}

//----------------------------

// LS3DF 0x10070500
int IGraph::Scrn_sy(){
   return (m_InitDesc.flags&IGINIT_CHILD_WINDOW) ? m_InitDesc.child_rect.bottom : m_InitDesc.size_y;
}

//----------------------------

// LS3DF 0x10070520
int IGraph::BPP(){
   return m_InitDesc.bpp;
}

//----------------------------

// LS3DF 0x10070530
D3DFORMAT IGraph::GetD3DFormat(){
   return m_D3DPresentParams.BackBufferFormat;
}

//----------------------------

// LS3DF 0x10070540
LS3D_RESULT IGraph::GetImageInfo(const char *name, unsigned short &sx, unsigned short &sy, unsigned char &bpp,
   unsigned int flags, int *file_handle){

   if(flags&1)
      return I3D_OK;
                              //the type is given by the first letter of the extension
   const char *ext = strrchr(name, '.');
   if(!ext)
      return I3DERR_BADTEXTURE;
   E_IMAGE_TYPE type;
   if(ext[1] == 'b' || ext[1] == 'B')
      type = IMAGE_BMP;
   else
   if(ext[1] == 't' || ext[1] == 'T')
      type = IMAGE_TGA;
   else
      return I3DERR_BADTEXTUREFORMAT;
   int h = dtaOpen(name, 0);
   if(h == -1)
      return I3DERR_NOFILE;
   switch(type){
   case IMAGE_BMP:
      {
         BITMAPFILEHEADER bf;
         if(dtaRead(h, &bf, sizeof(bf)) <= 0){
            dtaClose(h);
            return I3DERR_FILESYSTEM;
         }
         BITMAPINFOHEADER bi;
         if(dtaRead(h, &bi, sizeof(bi)) <= 0){
            dtaClose(h);
            return I3DERR_FILESYSTEM;
         }
         sx = (unsigned short)bi.biWidth;
         sy = (unsigned short)bi.biHeight;
         bpp = (unsigned char)bi.biBitCount;
      }
      break;
   case IMAGE_TGA:
      {
         S_tga_header tga;
         if(dtaRead(h, &tga, sizeof(tga)) <= 0){
            dtaClose(h);
            return I3DERR_FILESYSTEM;
         }
         sx = tga.width;
         sy = tga.height;
         bpp = tga.bpp;
      }
      break;
   default:
      dbgPrintf("IGraph::GetImageInfo() - Unsupported file format %s !", name);
      dtaClose(h);
      return I3DERR_BADTEXTUREFORMAT;
   }
                              //give the open file to the caller (LoadImage reads it from the start)
   if(file_handle){
      *file_handle = h;
      dtaSeek(h, 0, 0);
      return I3D_OK;
   }
   dtaClose(h);
   return I3D_OK;
}

//----------------------------
                              //one 8-bit channel of a 32-bit pixel
#define RLE_PIXEL(p) ((*(p) & mask) >> shift)

                              //RLE-compress one channel (mask, shift) of num_pixels pixels into dst; a block is
                              // a count byte (n - 1: n equal pixels follow as one byte; -n: n different pixels
                              // follow) and its data; return the size of the compressed data
// LS3DF 0x100706d0
short RLE8Encode(unsigned int *src, unsigned char *dst, int num_pixels, unsigned int mask, unsigned int shift){
   int size = 0;
   int num_left = num_pixels;
   unsigned int *in = src;
   unsigned char *out = dst;
   int run;
   while(num_left > 0){
      if(num_left > 2 && RLE_PIXEL(in) == RLE_PIXEL(in + 1) && RLE_PIXEL(in + 1) == RLE_PIXEL(in + 2)){
                              //repeated pixels
         for(run = 2; run < num_left; run++){
            if(RLE_PIXEL(in + run) != RLE_PIXEL(in + run - 1))
               break;
            if(run >= 127)
               break;
         }
         *out++ = (unsigned char)(run - 1);
         *out++ = (unsigned char)RLE_PIXEL(in);
         in += run;
         size += 2;
         num_left -= run;
      }else{
                              //different pixels, up to the next 3 equal ones
         for(run = 1; run < num_left; run++){
            if(num_left - run > 2 && RLE_PIXEL(in + run) == RLE_PIXEL(in + run + 1) &&
               RLE_PIXEL(in + run + 1) == RLE_PIXEL(in + run + 2))
               break;
            if(run >= 127)
               break;
         }
         *out++ = (unsigned char)-run;
         size++;
         for(int i = 0; i < run; i++){
            *out++ = (unsigned char)RLE_PIXEL(in);
            in++;
            size++;
            num_left--;
         }
      }
   }
   return (short)size;
}

//----------------------------
                              //byte order of a short / an int: little-endian to big-endian (LS3D has them out
                              // of line, LS3DF inlines them)
inline short ShortL2BEndian(short s){
   return ((s & 0xff) << 8) | ((s >> 8) & 0xff);
}

inline int IntL2BEndian(int i){
   return ((i & 0xff) << 24) | ((i & 0xff00) << 8) | ((i & 0xff0000) >> 8) | ((unsigned int)i >> 24);
}

//----------------------------
                              //RLE-compress one channel of a line into 'rle' and write its size (big-endian)
                              // and data to 'f'; uses 'size', 'size_be', 'rle', 'sx', 'f' of SaveShot (a
                              // macro: an inline function gives other stack slots; name is a guess)
#define WRITE_RLE_CHANNEL(src, mask, shift)\
   size = RLE8Encode(src, rle, sx, mask, shift);\
   size_be = ShortL2BEndian(size);\
   fwrite(&size_be, 2, 1, f);\
   fwrite(rle, size, 1, f);

//----------------------------
                              //header of a Wavefront .rla image (numbers are big-endian; names from the format's
                              // description)
struct S_rla_header{
   short window_left, window_right, window_bottom, window_top;
   short active_left, active_right, active_bottom, active_top;
   short frame;
   short storage_type;
   short num_chan, num_matte, num_aux;
   short revision;
   char gamma[16];
   char red_pri[24], green_pri[24], blue_pri[24], white_pt[24];
   int job_num;
   char name[128];
   char desc[128];
   char program[64];
   char machine[32];
   char user[32];
   char date[20];
   char aspect[24];
   char aspect_ratio[8];
   char chan[32];
   short field;
   char time[12];
   char filter[32];
   short chan_bits;
   short matte_type, matte_bits;
   short aux_type, aux_bits;
   char aux[32];
   char space[36];
   int next;                  //offset of the next image
};

// LS3DF 0x10070890
bool IGraph::SaveShot(const char *name, RECT *rc, unsigned int flags, void *z_buffer){
   if(!(flags&IGSHOT_MEMORY) && !strstr(name, ".TGA") && !strstr(name, ".tga"))
      dbgPrintf("!!IGraph::SaveShot() - WARNING! File extension isn't .TGA !! %s", name);

   IDirect3DSurface8 *render_target = NULL, *image = NULL, *z_surface = NULL;
   if(m_pD3DDevice8->GetRenderTarget(&render_target) < 0)
      return false;
   D3DSURFACE_DESC desc;
   if(render_target->GetDesc(&desc) < 0){
      render_target->Release();
      return false;
   }
                              //copy the render target (or 'rc' of it) into an image surface
                              //original bug: the result of CreateImageSurface is not checked; error returns
                              // below don't release (or unlock) everything
   if(!rc){
      m_pD3DDevice8->CreateImageSurface(desc.Width, desc.Height, desc.Format, &image);
      if(m_pD3DDevice8->CopyRects(render_target, NULL, 0, image, NULL) < 0){
         render_target->Release();
         return false;
      }
   }else{
                              //original bug: right and bottom are used as the size (right only for left = 0)
      desc.Width = rc->right;
      desc.Height = rc->bottom;
      desc.Size = 0;
      m_pD3DDevice8->CreateImageSurface(desc.Width, desc.Height, desc.Format, &image);
      POINT dst_point = {0, 0};
      if(m_pD3DDevice8->CopyRects(render_target, rc, 1, image, &dst_point) < 0){
         render_target->Release();
         return false;
      }
   }
   D3DLOCKED_RECT lr, z_lr;
   if(image->LockRect(&lr, NULL, D3DLOCK_NOSYSLOCK | D3DLOCK_READONLY) < 0){
      render_target->Release();
      image->Release();
      return false;
   }

   if((flags&IGSHOT_ZBUFFER) && !(flags&IGSHOT_MEMORY)){
                              //.rla file with the colors and the z-buffer
      m_pD3DDevice8->GetDepthStencilSurface(&z_surface);
      if(z_surface->LockRect(&z_lr, rc, D3DLOCK_NOSYSLOCK | D3DLOCK_READONLY) < 0){
         dbgPrintf("!!IGraph::SaveShot() - ERROR! Z-buffer pixel format isn't LOCKABLE !!");
         return false;
      }
      S_rla_header hdr;
                              //file name: the extension replaced by "rla"
                              //original bug: a name without '.' leaves rla_name uninitialized
      char rla_name[252];
      for(int i = strlen(name) - 1; i >= 0; i--){
         if(name[i] == '.'){
            strncpy(rla_name, name, i + 1);
            rla_name[i + 1] = 'r';
            rla_name[i + 2] = 'l';
            rla_name[i + 3] = 'a';
            rla_name[i + 4] = 0;
            break;
         }
      }
      int sx, sy;
      if(!rc){
         sx = Scrn_sx();
         sy = Scrn_sy();
      }else{
         sx = rc->right;
         sy = rc->bottom;
      }
      FILE *f = fopen(rla_name, "wb");
      if(!f){
         z_surface->UnlockRect();
         z_surface->Release();
         dbgPrintf("IGraph::SaveShot() - Cannot create file %s !!!", rla_name);
         return false;
      }
      memset(&hdr, 0, sizeof(hdr));
                              //1, 3, 8, -2 (big-endian)
      hdr.frame = 0x100;
      hdr.num_chan = 0x300;
      hdr.chan_bits = 0x800;
      hdr.revision = (short)0xfeff;
      hdr.active_right = hdr.window_right = ShortL2BEndian(sx - 1);
      hdr.active_top = hdr.window_top = ShortL2BEndian(sy - 1);
      strcpy(hdr.gamma, "2.2");
      strcpy(hdr.red_pri, "0.670 0.330");
      strcpy(hdr.green_pri, "0.210 0.710");
      strcpy(hdr.blue_pri, "0.140 0.080");
      strcpy(hdr.white_pt, "0.310 0.316");
      strcpy(hdr.program, "LS3D engine ( Z )");
      strncpy(hdr.name, rla_name, sizeof(hdr.name) - 1);
      strcpy(hdr.desc, "24bit RGB + 16bit Z-channel");
      strcpy(hdr.machine, "unknown");
      strcpy(hdr.user, "unknown");
      char date[16], time[16];
      _strdate(date);
      _strtime(time);
      sprintf(hdr.date, "%s  %s", date, time);
      sprintf(hdr.aspect, "%0.3f", (double)sx / sy);
      strcpy(hdr.chan, "rgb");
      fwrite(&hdr, sizeof(hdr), 1, f);
                              //file offsets of the lines (big-endian); written again at the end
      int *line_offsets = new int[sy];
      if(!line_offsets){
         z_surface->UnlockRect();
         z_surface->Release();
         dbgPrintf("IGraph::SaveShot() - Error saving depth !");
         fclose(f);
         return false;
      }
      fwrite(line_offsets, sizeof(int), sy, f);
      unsigned char *rle = new unsigned char[sx * 3];
      float *depth = new float[sx];
      unsigned int *rgb32 = new unsigned int[sx];
                              //lines are written bottom-up; pBits walks the lines
      lr.pBits = (unsigned char*)lr.pBits + (sy - 1) * lr.Pitch;
      z_lr.pBits = (unsigned char*)z_lr.pBits + (sy - 1) * z_lr.Pitch;
      unsigned int *rgb;
      if(desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8){
         rgb = rgb32;
         dbgPrintf("!!IGraph::SaveShot() - WARNING! Converting poor quality 16bit frame buffer to 32bit RLA !");
      }
      for(int y = 0; y < sy; y++){
         short size, size_be;
         line_offsets[y] = IntL2BEndian(ftell(f));
         int x;
         switch(desc.Format){
         case D3DFMT_R5G6B5:
            for(x = 0; x < sx; x++){
               unsigned short p = ((unsigned short*)lr.pBits)[x];
               unsigned char *dst = (unsigned char*)&rgb32[x];
               dst[2] = (p >> 8) & 0xf8;
               dst[1] = (p >> 3) & 0xfc;
               dst[0] = p << 3;
            }
            break;
         case D3DFMT_X1R5G5B5:
         case D3DFMT_A1R5G5B5:
            for(x = 0; x < sx; x++){
               unsigned short p = ((unsigned short*)lr.pBits)[x];
               unsigned char *dst = (unsigned char*)&rgb32[x];
               dst[2] = (p >> 7) & 0xf8;
               dst[1] = (p >> 2) & 0xf8;
               dst[0] = p << 3;
            }
            break;
         default:
            rgb = (unsigned int*)lr.pBits;
         }
         WRITE_RLE_CHANNEL(rgb, 0xff0000, 16);
         WRITE_RLE_CHANNEL(rgb, 0xff00, 8);
         WRITE_RLE_CHANNEL(rgb, 0xff, 0);
                              //depth: z (or 1 / w with the w-buffer) * 10000, as float
         for(x = 0; x < sx; x++){
            float z = 1.0f - ((unsigned short*)z_lr.pBits)[x] * (1.0f / 65535.0f);
            if(renderState[RS_USEWB])
               z = 1.0f / z;
            depth[x] = z * 10000.0f;
         }
         WRITE_RLE_CHANNEL((unsigned int*)depth, 0xff000000, 24);
         WRITE_RLE_CHANNEL((unsigned int*)depth, 0xff0000, 16);
         WRITE_RLE_CHANNEL((unsigned int*)depth, 0xff00, 8);
         WRITE_RLE_CHANNEL((unsigned int*)depth, 0xff, 0);
         lr.pBits = (unsigned char*)lr.pBits - lr.Pitch;
         z_lr.pBits = (unsigned char*)z_lr.pBits - z_lr.Pitch;
      }
      fseek(f, sizeof(hdr), SEEK_SET);
      fwrite(line_offsets, sizeof(int), sy, f);
      fclose(f);
      delete[] line_offsets;
      delete[] rle;
      delete[] depth;
      delete[] rgb32;
      z_surface->UnlockRect();
      z_surface->Release();
   }else{
      S_tga_header tga;
      memset(&tga, 0, sizeof(tga));
      tga.image_type = 2;     //uncompressed true color
      switch(desc.Format){
      case D3DFMT_R5G6B5:
      case D3DFMT_X1R5G5B5:
      case D3DFMT_A1R5G5B5:
         tga.bpp = 16;
         break;
      case D3DFMT_R8G8B8:
         tga.bpp = 24;
         break;
      case D3DFMT_A8R8G8B8:
      case D3DFMT_X8R8G8B8:
         tga.bpp = 32;
         break;
      }
      tga.width = (short)desc.Width;
      tga.height = (short)desc.Height;
      if(flags&IGSHOT_MEMORY){
                              //'name' is the buffer for the pixels, 'z_buffer' for the z-buffer (16 bits)
         if((flags&IGSHOT_ZBUFFER) && z_buffer){
            m_pD3DDevice8->GetDepthStencilSurface(&z_surface);
            if(z_surface->LockRect(&z_lr, rc, D3DLOCK_NOSYSLOCK | D3DLOCK_READONLY) < 0){
               dbgPrintf("!!IGraph::SaveShot() - ERROR! Z-buffer pixel format isn't LOCKABLE !!");
               return false;
            }
            z_lr.pBits = (unsigned char*)z_lr.pBits + (tga.height - 1) * z_lr.Pitch;
            for(int y = tga.height; y; y--){
               memcpy(z_buffer, z_lr.pBits, tga.width * 2);
               z_buffer = (unsigned char*)z_buffer + tga.width * 2;
               z_lr.pBits = (unsigned char*)z_lr.pBits - z_lr.Pitch;
            }
            z_surface->UnlockRect();
            z_surface->Release();
         }
                              //pBits walks the lines bottom-up
         lr.pBits = (unsigned char*)lr.pBits + (tga.height - 1) * lr.Pitch;
         if((flags&IGSHOT_24BIT) && desc.Format != D3DFMT_R8G8B8){
            for(int y = tga.height; y; y--){
               int x;
               switch(desc.Format){
               case D3DFMT_R5G6B5:
                  for(x = 0; x < tga.width; x++){
                     unsigned short p = ((unsigned short*)lr.pBits)[x];
                     ((unsigned char*)name)[x * 3 + 2] = (p >> 8) & 0xf8;
                     ((unsigned char*)name)[x * 3 + 1] = (p >> 3) & 0xfc;
                     ((unsigned char*)name)[x * 3 + 0] = p << 3;
                  }
                  break;
               case D3DFMT_X1R5G5B5:
               case D3DFMT_A1R5G5B5:
                  for(x = 0; x < tga.width; x++){
                     unsigned short p = ((unsigned short*)lr.pBits)[x];
                     ((unsigned char*)name)[x * 3 + 2] = (p >> 7) & 0xf8;
                     ((unsigned char*)name)[x * 3 + 1] = (p >> 2) & 0xf8;
                     ((unsigned char*)name)[x * 3 + 0] = p << 3;
                  }
                  break;
               case D3DFMT_A8R8G8B8:
               case D3DFMT_X8R8G8B8:
                  for(x = 0; x < tga.width; x++){
                     ((unsigned char*)name)[x * 3 + 0] = ((unsigned char*)lr.pBits)[x * 4 + 0];
                     ((unsigned char*)name)[x * 3 + 1] = ((unsigned char*)lr.pBits)[x * 4 + 1];
                     ((unsigned char*)name)[x * 3 + 2] = ((unsigned char*)lr.pBits)[x * 4 + 2];
                  }
                  break;
               }
               name += tga.width * 3;
               lr.pBits = (unsigned char*)lr.pBits - lr.Pitch;
            }
         }else{
            for(int y = tga.height; y; y--){
               memcpy((void*)name, lr.pBits, tga.bpp / 8 * tga.width);
               name += tga.bpp / 8 * tga.width;
               lr.pBits = (unsigned char*)lr.pBits - lr.Pitch;
            }
         }
      }else{
         FILE *f = fopen(name, "wb");
         if(!f){
            render_target->Release();
            image->Release();
            dbgPrintf("IGraph::SaveShot() - Cannot create file %s !!!", name);
            return false;
         }
         fwrite(&tga, sizeof(tga), 1, f);
                              //pBits walks the lines bottom-up
         lr.pBits = (unsigned char*)lr.pBits + (tga.height - 1) * lr.Pitch;
         if(desc.Format == D3DFMT_R5G6B5){
            for(int y = tga.height; y; y--){
                              //.tga has no 565 format: convert to 555 (in the locked surface)
               for(int x = tga.width; x--; )
                  ((unsigned short*)lr.pBits)[x] = ((((unsigned short*)lr.pBits)[x] >> 1) & 0x7fe0) | (((unsigned short*)lr.pBits)[x] & 0x1f);
               fwrite(lr.pBits, 1, tga.bpp / 8 * tga.width, f);
               lr.pBits = (unsigned char*)lr.pBits - lr.Pitch;
            }
         }else{
            for(int y = tga.height; y; y--){
               fwrite(lr.pBits, 1, tga.bpp / 8 * tga.width, f);
               lr.pBits = (unsigned char*)lr.pBits - lr.Pitch;
            }
         }
         fclose(f);
      }
   }
   image->UnlockRect();
   image->Release();
   render_target->Release();
   return true;
}

//----------------------------

// LS3DF 0x100716a0
LS3D_RESULT IGraph::KeyboardInit(unsigned int flags){
   KeyboardClose();
   m_KeyFlags = flags;
   HRESULT hr = m_pDI8->CreateDevice(GUID_SysKeyboard, &m_pDIKeyboard8, NULL);
#ifndef NO_LINE_DIRECTIVES
#line 3785
#endif
   CHECK_D3D(hr);
   hr = m_pDIKeyboard8->SetDataFormat(&c_dfDIKeyboard);
#ifndef NO_LINE_DIRECTIVES
#line 3788
#endif
   CHECK_D3D(hr);
   if(m_KeyFlags&IGKEYB_EXCLUSIVE)
      hr = m_pDIKeyboard8->SetCooperativeLevel(m_MainHWnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND);
   else
      hr = m_pDIKeyboard8->SetCooperativeLevel(m_MainHWnd, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND);
#ifndef NO_LINE_DIRECTIVES
#line 3798
#endif
   CHECK_D3D(hr);
   m_pDIKeyboard8->Acquire();
   m_KeyboardInitIsOK = true;
   UpdateKeyboardData();
   memcpy(m_OldKeyboardData, m_KeyboardData, sizeof(m_KeyboardData));
   m_BufDIKey = 0;
   m_WmCharacter = 0;
   m_RetChar = 0;
   ClearBufferedKeys();
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100717b0
bool IGraph::IsKeyboardInit(){
   return m_KeyboardInitIsOK;
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadIGraph4(int a, int b){
   a = LayoutIcfPadIGraph4(a, b);
   a = LayoutIcfPadIGraph4(a, b);
   a = LayoutIcfPadIGraph4(a, b);
   a = LayoutIcfPadIGraph4(a, b);
   a = LayoutIcfPadIGraph4(a, b);
   a = LayoutIcfPadIGraph4(a, b);
   a = LayoutIcfPadIGraph4(a, b);
   a = a * b + 3;
   a = a * b + 5;
   a = a * b + 7;
   a = a * b + 9;
   a = a * b + 11;
   a = a * b + 13;
   a = a * b + 15;
   a = a * b + 17;
   a = a * b + 19;
   a = a * b + 21;
   a = a * b + 23;
   a = a * b + 25;
   a = a * b + 27;
   a = a * b + 29;
   a = a * b + 31;
   a = a * b + 33;
   a = a * b + 35;
   a = a * b + 37;
   a = a * b + 39;
   a = a * b + 41;
   a = a * b + 43;
   a = a * b + 45;
   return a;
}

// LS3DF 0x100717c0
void IGraph::KeyboardClose(){
   if(m_pDIKeyboard8){
      m_pDIKeyboard8->Unacquire();
      m_pDIKeyboard8->Release();
      m_pDIKeyboard8 = NULL;
   }
   m_KeyboardInitIsOK = false;
}

//----------------------------

// LS3DF 0x100717f0
LS3D_RESULT IGraph::UpdateKeyboardData(){
   if(!m_pDIKeyboard8)
      return I3DERR_NOTINITIALIZED;
   memcpy(m_OldKeyboardData, m_KeyboardData, sizeof(m_KeyboardData));
   memset(m_KeyboardData, 0, sizeof(m_KeyboardData));
   HRESULT hr = m_pDIKeyboard8->GetDeviceState(sizeof(m_KeyboardData), m_KeyboardData);
   if(FAILED(hr)){
                              //device lost, acquire it again
      while(m_pDIKeyboard8->Acquire() == DIERR_INPUTLOST)
         ProcessWinMessages();
      hr = m_pDIKeyboard8->GetDeviceState(sizeof(m_KeyboardData), m_KeyboardData);
      if(FAILED(hr)){
         memset(m_KeyboardData, 0, sizeof(m_KeyboardData));
         return I3D_OK;
      }
   }else
   if(!(m_InitDesc.flags&IGINIT_NO_DEBUG_KEYS) && (m_KeyboardData[DIK_LSHIFT]&0x80) &&
      (m_KeyboardData[DIK_LMENU]&0x80) && (m_KeyboardData[DIK_LCONTROL]&0x80)){
                              //Ctrl+Alt+left Shift+F12: FPS counter on/off, F11: m_F11Switch
      if((m_KeyboardData[DIK_F12]&0x80) && !(m_OldKeyboardData[DIK_F12]&0x80))
         m_ShowFPS = !m_ShowFPS;
      if((m_KeyboardData[DIK_F11]&0x80) && !(m_OldKeyboardData[DIK_F11]&0x80))
         m_F11Switch = !m_F11Switch;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10071910
unsigned int IGraph::GetBufferedKey(){
                              //remove the first key of the queue
   memmove(m_KeyBuffer, m_KeyBuffer + 1, sizeof(m_KeyBuffer) - sizeof(m_KeyBuffer[0]));
   m_KeyBuffer[31] = 0;
   return m_KeyBuffer[0];
}

//----------------------------

// LS3DF 0x10071940
void IGraph::ClearBufferedKeys(){
   memset(m_KeyBuffer, 0, sizeof(m_KeyBuffer));
}

//----------------------------

// LS3DF 0x10071960
unsigned int IGraph::ReadKey(){
   if(m_KeyFlags&IGKEYB_BUFFERED){
      unsigned int key = m_BufDIKey;
      m_BufDIKey = 0;
      m_RetChar = m_WmCharacter;
      m_WmCharacter = 0;
      return key;
   }
   for(int i = 0; i < 256; i++){
      if(!(m_KeyboardData[i]&0x80) || m_OldKeyboardData[i])
         continue;
      if(i == DIK_LCONTROL || i == DIK_RCONTROL || i == DIK_LSHIFT || i == DIK_RSHIFT || i == DIK_LMENU ||
         i == DIK_RMENU)
         continue;
                              //shift, ctrl and alt
      m_RetChar = TranslateKey(i, GetShiftKeys(false) & 0xd);
      return i;
   }
   return 0;
}

//----------------------------

// LS3DF 0x10071a10
unsigned int IGraph::GetAscii(){
   unsigned int ascii = m_RetChar;
   m_RetChar = 0;
   return ascii;
}

//----------------------------

// LS3DF 0x10071a30
bool IGraph::TestKey(unsigned char key){
   return (m_KeyboardData[key] >> 7);
}

//----------------------------

// LS3DF 0x10071a50
LS3D_RESULT IGraph::DefineKeys(const char *keys, unsigned int num){
   if(!keys || num > sizeof(m_ReadKeysBuffer))
      return I3DERR_INVALIDPARAMS;
   memset(m_ReadKeysBuffer, 0, sizeof(m_ReadKeysBuffer));
   memcpy(m_ReadKeysBuffer, keys, num);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10071aa0
__int64 IGraph::ReadKeys(){
   __int64 keys = 0;
   for(int i = 0; i < 64; i++){
      unsigned char key = m_ReadKeysBuffer[i];
      if(key > 0 && (m_KeyboardData[key]&0x80))
         keys |= (__int64)1 << i;
   }
   return keys;
}

//----------------------------

// LS3DF 0x10071af0
bool IGraph::KeyShift(){
   if((m_KeyboardData[DIK_LSHIFT]&0x80) || (m_KeyboardData[DIK_RSHIFT]&0x80))
      return true;
   return false;
}

//----------------------------

// LS3DF 0x10071b10
bool IGraph::KeyCtrl(){
   if((m_KeyboardData[DIK_LCONTROL]&0x80) || (m_KeyboardData[DIK_RCONTROL]&0x80))
      return true;
   return false;
}

//----------------------------

// LS3DF 0x10071b30
bool IGraph::KeyAlt(){
   if((m_KeyboardData[DIK_LMENU]&0x80) || (m_KeyboardData[DIK_RMENU]&0x80))
      return true;
   return false;
}

//----------------------------

                              //bits: 1 = shift, 4 = ctrl, 8 = alt; left/right: 0x20/0x40 shift, 0x80/0x100 ctrl,
                              // 0x200/0x400 alt
// LS3DF 0x10071b50
unsigned int IGraph::GetShiftKeys(bool update){
   if(update)
      UpdateKeyboardData();
   unsigned int keys = 0;
   if(KeyShift()){
      keys |= 1;
      if(m_KeyboardData[DIK_LSHIFT]&0x80)
         keys |= 0x20;
      if(m_KeyboardData[DIK_RSHIFT]&0x80)
         keys |= 0x40;
   }
   if(KeyCtrl()){
      keys |= 4;
      if(m_KeyboardData[DIK_LCONTROL]&0x80)
         keys |= 0x80;
      if(m_KeyboardData[DIK_RCONTROL]&0x80)
         keys |= 0x100;
   }
   if(KeyAlt()){
      keys |= 8;
      if(m_KeyboardData[DIK_LMENU]&0x80)
         keys |= 0x200;
      if(m_KeyboardData[DIK_RMENU]&0x80)
         keys |= 0x400;
   }
   return keys;
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadIGraph5(int a, int b){
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   a = LayoutIcfPadIGraph5(a, b);
   return a;
}

// LS3DF 0x10071c00
unsigned char IGraph::TranslateKey(unsigned char key, unsigned int flags){
   for(S_key_translate *kt = key_translate_table; kt->key; kt++){
      if(kt->key == key){
         if(flags&1)
            return kt->shifted;
         return kt->normal;
      }
   }
   return 0;
}

//----------------------------

// LS3DF 0x10071c40
const wchar_t *IGraph::GetKeyName(unsigned int key){
   if(!m_pDIKeyboard8)
      return NULL;
   static DIPROPSTRING di_prop_name;   //LS3DF 0x101c5718 (hash-fitted name)
   memset(&di_prop_name, 0, sizeof(di_prop_name));
   di_prop_name.diph.dwSize = sizeof(DIPROPSTRING);
   di_prop_name.diph.dwHeaderSize = sizeof(DIPROPHEADER);
   di_prop_name.diph.dwObj = key;
   di_prop_name.diph.dwHow = DIPH_BYOFFSET;
   if(m_pDIKeyboard8->GetProperty(DIPROP_KEYNAME, &di_prop_name.diph) != DI_OK)
      return NULL;
   return di_prop_name.wsz;
}

//----------------------------
                              //mode: 0 = DirectInput non-exclusive, 1 = exclusive; -1 returns the current mode
// LS3DF 0x10071ca0
LS3D_RESULT IGraph::MouseInit(unsigned int mode){
   if(mode == 0xffffffff)
      return (LS3D_RESULT)m_MouseMode;
   if(m_pDIMouse8 && !m_MouseMode && mode == 1){
                              //wait until all buttons are released
      do{
         ProcessWinMessages();
         UpdateMouseData();
      }while((m_MouseData.rgbButtons[0]&0x80) || (m_MouseData.rgbButtons[1]&0x80) ||
         (m_MouseData.rgbButtons[2]&0x80));
   }
   MouseClose();
   HRESULT hr = m_pDI8->CreateDevice(GUID_SysMouse, &m_pDIMouse8, NULL);
#ifndef NO_LINE_DIRECTIVES
#line 4450
#endif
   CHECK_D3D(hr);
   m_MouseCaps.dwSize = sizeof(m_MouseCaps);
   m_pDIMouse8->GetCapabilities(&m_MouseCaps);
   hr = m_pDIMouse8->SetDataFormat(&c_dfDIMouse);
#ifndef NO_LINE_DIRECTIVES
#line 4459
#endif
   CHECK_D3D(hr);
   if(!mode)
      hr = m_pDIMouse8->SetCooperativeLevel(m_MainHWnd, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND);
   else
      hr = m_pDIMouse8->SetCooperativeLevel(m_MainHWnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND);
#ifndef NO_LINE_DIRECTIVES
#line 4469
#endif
   CHECK_D3D(hr);
   m_pDIMouse8->Acquire();
   m_MouseMode = mode;
   m_MouseInitIsOK = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10071dc0
bool IGraph::IsMouseInit(){
   return m_MouseInitIsOK;
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadIGraph6(int a, int b){
   a = LayoutIcfPadIGraph6(a, b);
   a = LayoutIcfPadIGraph6(a, b);
   a = LayoutIcfPadIGraph6(a, b);
   a = LayoutIcfPadIGraph6(a, b);
   a = a * b + 3;
   a = a * b + 5;
   a = a * b + 7;
   a = a * b + 9;
   a = a * b + 11;
   a = a * b + 13;
   a = a * b + 15;
   a = a * b + 17;
   a = a * b + 19;
   a = a * b + 21;
   return a;
}

// LS3DF 0x10071dd0
void IGraph::MouseClose(){
   if(m_pDIMouse8){
      m_pDIMouse8->Unacquire();
      m_pDIMouse8->Release();
      m_pDIMouse8 = NULL;
   }
   m_MouseMode = 0xffffffff;
   memset(&m_MouseData, 0, sizeof(m_MouseData));
   m_MouseInitIsOK = false;
}

//----------------------------
                              //read the mouse state; in exclusive mode add the movement to m_MousePos
// LS3DF 0x10071e20
LS3D_RESULT IGraph::UpdateMouseData(){
   if(!m_pDIMouse8)
      return I3DERR_NOTINITIALIZED;
   HRESULT hr = m_pDIMouse8->GetDeviceState(sizeof(m_MouseData), &m_MouseData);
   if(FAILED(hr)){
                              //device lost, acquire it again
      m_pDIMouse8->Acquire();
      hr = m_pDIMouse8->GetDeviceState(sizeof(m_MouseData), &m_MouseData);
      if(FAILED(hr)){
         memset(&m_MouseData, 0, sizeof(m_MouseData));
         return I3DERR_GENERIC;
      }
   }
                              //no wheel
   if(m_MouseCaps.dwAxes < 3)
      m_MouseData.lZ = 0;
   if(!m_MouseMode){
                              //cursor position relative to the client area
      POINT pt;
      GetCursorPos(&pt);
      RECT rc;
      if(m_InitDesc.flags&IGINIT_CHILD_WINDOW)
         GetWindowRect(m_ChildHWnd, &rc);
      else
      if(m_InitDesc.flags&IGINIT_FULLSCREEN)
         SetRect(&rc, 0, 0, Scrn_sx(), Scrn_sy());
      else{
         GetWindowRect(m_MainHWnd, &rc);
         int frame_x = GetSystemMetrics(SM_CXFIXEDFRAME);
         int frame_y = GetSystemMetrics(SM_CYFIXEDFRAME);
         int caption_y = GetSystemMetrics(SM_CYCAPTION);
         int menu_y = (m_InitDesc.flags&IGINIT_MENU) ? GetSystemMetrics(SM_CYMENU) : 0;
         rc.left += frame_x;
         rc.top += frame_y + caption_y + menu_y;
      }
      pt.x -= rc.left;
      pt.y -= rc.top;
                              //original bug: pt is not stored (LS3D sets m_MousePos = pt), so in
                              // non-exclusive mode m_MousePos changes only by SetMousePos
   }else{
      m_MousePos.x += m_MouseData.lX;
      m_MousePos.y += m_MouseData.lY;
   }
   if(m_LeftHandedMouse){
                              //swap left and right button
      BYTE left = m_MouseData.rgbButtons[0];
      m_MouseData.rgbButtons[0] = m_MouseData.rgbButtons[1];
      m_MouseData.rgbButtons[1] = left;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10071f90
int IGraph::Mouse_rx(){
   return m_MouseData.lX;
}

//----------------------------

// LS3DF 0x10071fa0
int IGraph::Mouse_ry(){
   return m_MouseData.lY;
}

//----------------------------

// LS3DF 0x10071fb0
int IGraph::Mouse_rz(){
   return m_MouseData.lZ;
}

//----------------------------

// LS3DF 0x10071fc0
void IGraph::SetMousePos(int x, int y){
   m_MousePos.x = x;
   m_MousePos.y = y;
   if(!(m_InitDesc.flags&IGINIT_FULLSCREEN)){
                              //client area position to screen position
      RECT rc;
      if(m_InitDesc.flags&IGINIT_CHILD_WINDOW)
         GetWindowRect(m_ChildHWnd, &rc);
      else{
         GetWindowRect(m_MainHWnd, &rc);
         int frame_x = GetSystemMetrics(SM_CXFIXEDFRAME);
         int frame_y = GetSystemMetrics(SM_CYFIXEDFRAME);
         int caption_y = GetSystemMetrics(SM_CYCAPTION);
         int menu_y = (m_InitDesc.flags&IGINIT_MENU) ? GetSystemMetrics(SM_CYMENU) : 0;
         rc.left += frame_x;
         rc.top += frame_y + caption_y + menu_y;
      }
      m_MousePos.x += rc.left;
      m_MousePos.y += rc.top;
   }
   if(!m_MouseMode)
      SetCursorPos(m_MousePos.x, m_MousePos.y);
}

//----------------------------

// LS3DF 0x100720a0
int IGraph::Mouse_x(){
   return m_MousePos.x;
}

//----------------------------

// LS3DF 0x100720b0
int IGraph::Mouse_y(){
   return m_MousePos.y;
}

//----------------------------

// LS3DF 0x100720c0
unsigned int IGraph::GetMouseButtons(){
   unsigned int buttons = 0;
   if(m_MouseData.rgbButtons[0]&0x80)
      buttons |= 1;
   if(m_MouseData.rgbButtons[2]&0x80)
      buttons |= 4;
   if(m_MouseData.rgbButtons[1]&0x80)
      buttons |= 2;
   return buttons;
}

//----------------------------

// LS3DF 0x100720f0
void IGraph::NullTimer(){
   m_InternalTimer = timeGetTime();
}

//----------------------------

// LS3DF 0x10072100
unsigned int IGraph::GetTimer(unsigned int min, unsigned int max){
   unsigned int last = m_InternalTimer;
   NullTimer();
   unsigned int time = m_InternalTimer - last;
   if(time < min){
      unsigned int wait = min - time;
      Sleep(wait);
      m_InternalTimer += wait;
      return min;
   }
   if(max > 0 && time > max)
      time = max;
   return time;
}

//----------------------------

// LS3DF 0x10072150
C_string m_SearchFullNameInList(C_list<char*> *list, const char *name){
                              //explicitly initialized: LS3DF has them after the other globals of the object
   static char last_dir[256] = {0}; //LS3DF 0x101c59d8, folder of the file found last
   static bool last_dir_valid = false;   //LS3DF 0x101c5ad8
   char path[256];
   WIN32_FIND_DATA find_data;
   HANDLE find;
   if(strchr(name, '\\')){
      find = FindFirstFile(name, &find_data);
      if(find != INVALID_HANDLE_VALUE){
         FindClose(find);
         return C_string(name);
      }
   }
   if(last_dir_valid){
      strcpy(path, last_dir);
      strcat(path, name);
      find = FindFirstFile(path, &find_data);
      if(find != INVALID_HANDLE_VALUE){
         FindClose(find);
         return C_string(path);
      }
   }
   for(int i = list->size(); i--; ){
      const char *dir = (*list)[i];
      strcpy(path, dir);
      strcat(path, name);
      find = FindFirstFile(path, &find_data);
      if(find != INVALID_HANDLE_VALUE){
         FindClose(find);
         strcpy(last_dir, dir);
         last_dir_valid = true;
         return C_string(path);
      }
   }
   last_dir_valid = false;
   return C_string();
}

//----------------------------
                              //add a copy of dir (with '\\' at the end) to list; with recursive also all its
                              // subfolders
// LS3DF 0x100723e0
LS3D_RESULT m_AddNameToList(C_list<char*> *list, const char *dir, bool recursive){
   int len = strlen(dir);
   char *name = new char[len + 2];
   if(!name){
      dbgPrintf(" !! Out of memory !! \tI3D_driver::m_AddNameToList()");
      return I3DERR_OUTOFMEM;
   }
   strcpy(name, dir);
   int last = len - 1;
   if(dir[last] != '\\'){
      name[last + 1] = '\\';
      name[last + 2] = 0;
   }
   list->push_back(name);
   if(recursive){
      char path[256];
      WIN32_FIND_DATA find_data;
      strcpy(path, dir);
      strcat(path, "\\*.*");
      HANDLE find = FindFirstFile(path, &find_data);
      if(find == INVALID_HANDLE_VALUE){
         dbgPrintf("Could not open current directory %s  \tI3D_driver::m_AddNameToList()", dir);
         return I3D_OK;
      }
      do{
         if(find_data.cFileName[0] != '.' && (find_data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){
            strcpy(path, dir);
            strcat(path, "\\");
            strcat(path, find_data.cFileName);
            m_AddNameToList(list, path, true);
         }
      }while(FindNextFile(find, &find_data));
      FindClose(find);
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100725f0
LS3D_RESULT IGraph::AddMapsDir(const char *dir, bool recursive){
   return m_AddNameToList(&m_MapsList, dir, recursive);
}

//----------------------------

// LS3DF 0x10072610
LS3D_RESULT IGraph::DeleteMapsDir(const char *dir){
   for(int i = m_MapsList.size(); i; ){
      char *name = m_MapsList[--i];
      if(strstr(name, dir)){
         delete[] name;
         m_MapsList.fast_remove(i);
      }
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10072670
void IGraph::ClearMapDirs(){
   for(int i = m_MapsList.size(); i; )
      delete[] m_MapsList[--i];
   m_MapsList.clear();
}

//----------------------------

// LS3DF 0x100726d0
ITexture **IGraph::GetCachedTextures(){
   return m_CachedTextureList.begin();
}

//----------------------------

// LS3DF 0x100726e0
unsigned int IGraph::GetCachedTextureCnt(){
   return m_CachedTextureList.size();
}

//----------------------------

// LS3DF 0x100726f0
ITexture **IGraph::GetUncachedTextures(){
   return m_UncachedTextureList.begin();
}

//----------------------------

// LS3DF 0x10072700
unsigned int IGraph::GetUncachedTextureCnt(){
   return m_UncachedTextureList.size();
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadIGraph7(int a, int b){
   a = LayoutIcfPadIGraph7(a, b);
   a = LayoutIcfPadIGraph7(a, b);
   a = LayoutIcfPadIGraph7(a, b);
   a = LayoutIcfPadIGraph7(a, b);
   a = LayoutIcfPadIGraph7(a, b);
   a = LayoutIcfPadIGraph7(a, b);
   a = LayoutIcfPadIGraph7(a, b);
   a = LayoutIcfPadIGraph7(a, b);
   a = a * b + 3;
   a = a * b + 5;
   a = a * b + 7;
   a = a * b + 9;
   a = a * b + 11;
   a = a * b + 13;
   a = a * b + 15;
   return a;
}

// LS3DF 0x10072710
bool IGraph::SetGammaRamp(LS3DGAMMARAMP *ramp, unsigned int flags){
   if(!(m_HardwareCaps&HWCAPS_GAMMA))
      return false;
   m_pD3DDevice8->SetGammaRamp(flags ? D3DSGR_CALIBRATE : D3DSGR_NO_CALIBRATION, (D3DGAMMARAMP*)ramp);
   return true;
}

//----------------------------

// LS3DF 0x10072750
bool IGraph::GetGammaRamp(LS3DGAMMARAMP *ramp){
   if(!(m_HardwareCaps&HWCAPS_GAMMA))
      return false;
   m_pD3DDevice8->GetGammaRamp((D3DGAMMARAMP*)ramp);
   if(m_HardwareCaps&HWCAPS_GAMMA_8BIT){
      for(int i = 256; i--; ){
         ramp->red[i] |= ramp->red[i] << 8;
         ramp->green[i] |= ramp->green[i] << 8;
         ramp->blue[i] |= ramp->blue[i] << 8;
      }
   }
   return true;
}

//----------------------------
                              //'const float &scale_x' of the nearest pixel branch: gives LS3DF's
                              // instruction order in the box filter (see docs/todo-after-matching.md)
// LS3DF 0x100727d0
bool IGraph::ResizeImage(int src_sx, int src_sy, unsigned int src_pitch, unsigned char *src, int dst_sx,
   int dst_sy, unsigned int dst_pitch, unsigned char **dst, unsigned int bpp, int filter){

   if(bpp != 4 && bpp != 3)
      dbgPrintf("IGraph::ResizeImage() - ERROR!! Stride must be 3 ( 24bit image ) or 4 ( 32bit image ) !!");
   if(!*dst){
      *dst = new unsigned char[dst_sx * dst_sy * bpp];
      if(!*dst)
         return false;
   }
   unsigned char *dp = *dst;
   if(filter && src_sx >= dst_sx && src_sy >= dst_sy){
                              //box filter: average of the source pixels under the destination pixel,
                              // pixels on the border weighted by their covered part
      float scale_x = (float)(src_sx - 1) / dst_sx;
      float scale_y = (float)(src_sy - 1) / dst_sy;
      for(int y = 0; y < dst_sy; y++){
         for(int x = 0; x < dst_sx; x++){
                              //source area: rows y0..y1; iy0..iy1 = rows fully inside, wy0 / wy1 =
                              // covered parts of rows iy0 - 1 and iy0 + ny
            float y0 = y * scale_y, y1 = (y + 1) * scale_y;
            int iy0 = (int)y0 + 1, iy1 = (int)y1;
                              //sums of the weighted bytes 0..3 of the pixels, sum of the weights
            float c0 = 0.0f, c1 = 0.0f, c2 = 0.0f, c3 = 0.0f;
            float weight = 0.0f;
            float wy0, wy1;
            if(iy0 > iy1){
               wy0 = y1 - y0;
               wy1 = 0.0f;
            }else{
               wy0 = iy0 - y0;
               wy1 = y1 - iy1;
            }
            int ny = iy1 - iy0 < 0 ? 0 : iy1 - iy0;
                              //the same for the columns
            float x0 = x * scale_x, x1 = (x + 1) * scale_x;
            int ix0 = (int)x0 + 1, ix1 = (int)x1;
            float wx0, wx1;
            if(ix0 > ix1){
               wx0 = x1 - x0;
               wx1 = 0.0f;
            }else{
               wx0 = ix0 - x0;
               wx1 = x1 - ix1;
            }
            int nx = ix1 - ix0 < 0 ? 0 : ix1 - ix0;
                              //(byte 3 is read at i * 4, not i * bpp: same, it is read only for bpp 4)
                              //top row
            if(wy0 > MRG_ZERO){
               int ofs = (ix0 - 1) * bpp + (iy0 - 1) * src_pitch;
               if(wx0 > MRG_ZERO){
                  c0 += src[ofs] * wx0 * wy0;
                  c1 += src[ofs + 1] * wx0 * wy0;
                  c2 += src[ofs + 2] * wx0 * wy0;
                  if(bpp == 4)
                     c3 += src[ofs + 3] * wx0 * wy0;
                  weight += wx0 * wy0;
               }
               if(nx > 0){
                  for(int i = 1; i <= nx; i++){
                     c0 += src[ofs + i * bpp] * wy0;
                     c1 += src[ofs + i * bpp + 1] * wy0;
                     c2 += src[ofs + i * bpp + 2] * wy0;
                     if(bpp == 4)
                        c3 += src[ofs + i * 4 + 3] * wy0;
                  }
                  weight += nx * wy0;
               }
               if(wx1 > MRG_ZERO){
                  int last = nx + 1;
                  c0 += src[ofs + last * bpp] * wx1 * wy0;
                  c1 += src[ofs + last * bpp + 1] * wx1 * wy0;
                  c2 += src[ofs + last * bpp + 2] * wx1 * wy0;
                  if(bpp == 4)
                     c3 += src[ofs + last * 4 + 3] * wx1 * wy0;
                  weight += wx1 * wy0;
               }
            }
                              //full rows
            if(ny > 0){
               if(wx0 > MRG_ZERO){
                  for(int j = 0; j < ny; j++){
                     unsigned int ofs = (ix0 - 1) * bpp + (iy0 + j) * src_pitch;
                     c0 += src[ofs] * wx0;
                     c1 += src[ofs + 1] * wx0;
                     c2 += src[ofs + 2] * wx0;
                     if(bpp == 4)
                        c3 += src[ofs + 3] * wx0;
                  }
                  weight += ny * wx0;
               }
               if(nx > 0){
                  for(int j = 0; j < ny; j++){
                     int row = (iy0 + j) * src_pitch;
                     for(int i = 0; i < nx; i++){
                              //bug of the original: 'ofs' already has the column i, the index adds
                              // it again (reads pixel ix0 + 2 * i)
                        int ofs = (ix0 + i) * bpp + row;
                        c0 += src[ofs + i * bpp];
                        c1 += src[ofs + i * bpp + 1];
                        c2 += src[ofs + i * bpp + 2];
                        if(bpp == 4)
                           c3 += src[ofs + i * 4 + 3];
                     }
                  }
                  weight += nx * ny;
               }
               if(wx1 > MRG_ZERO){
                  for(int j = 0; j < ny; j++){
                     int ofs = (ix0 + nx) * bpp + (iy0 + j) * src_pitch;
                     c0 += src[ofs] * wx1;
                     c1 += src[ofs + 1] * wx1;
                     c2 += src[ofs + 2] * wx1;
                     if(bpp == 4)
                        c3 += src[ofs + 3] * wx1;
                  }
                  weight += ny * wx1;
               }
            }
                              //bottom row
            if(wy1 > MRG_ZERO){
               int ofs = (ix0 - 1) * bpp + (iy0 + ny) * src_pitch;
               if(wx0 > MRG_ZERO){
                  c0 += src[ofs] * wx0 * wy1;
                  c1 += src[ofs + 1] * wx0 * wy1;
                  c2 += src[ofs + 2] * wx0 * wy1;
                  if(bpp == 4)
                     c3 += src[ofs + 3] * wx0 * wy1;
                  weight += wx0 * wy1;
               }
               if(nx > 0){
                  for(int i = 1; i <= nx; i++){
                     c0 += src[ofs + i * bpp] * wy1;
                     c1 += src[ofs + i * bpp + 1] * wy1;
                     c2 += src[ofs + i * bpp + 2] * wy1;
                     if(bpp == 4)
                        c3 += src[ofs + i * 4 + 3] * wy1;
                  }
                  weight += nx * wy1;
               }
               if(wx1 > MRG_ZERO){
                  int last = nx + 1;
                  c0 += src[ofs + last * bpp] * wx1 * wy1;
                  c1 += src[ofs + last * bpp + 1] * wx1 * wy1;
                  c2 += src[ofs + last * bpp + 2] * wx1 * wy1;
                  if(bpp == 4)
                     c3 += src[ofs + last * 4 + 3] * wx1 * wy1;
                  weight += wx1 * wy1;
               }
            }
            if(weight <= MRG_ZERO){
                              //nothing covered: magenta
               c0 = 255.0f;
               c1 = 0.0f;
               c2 = 255.0f;
               c3 = 255.0f;
            }else{
               float k = 1.0f / weight;
               c0 *= k;
               c1 *= k;
               c2 *= k;
               c3 *= k;
            }
            dp[0] = FloatToInt(c0);
            dp[1] = FloatToInt(c1);
            dp[2] = FloatToInt(c2);
            if(bpp == 4)
               dp[3] = FloatToInt(c3);
            dp += bpp;
         }
         dp += dst_pitch - dst_sx * bpp;
      }
   }else{
                              //nearest pixel
      const float &scale_x = (float)src_sx / dst_sx;
      float scale_y = (float)src_sy / dst_sy;
      for(int y = 0; y < dst_sy; y++){
         for(int x = 0; x < dst_sx; x++){
            memcpy(dp, src + (int)(y * scale_y) * src_pitch + (int)(x * scale_x) * bpp, bpp);
            dp += bpp;
         }
         dp += dst_pitch - dst_sx * bpp;
      }
   }
   return true;
}
