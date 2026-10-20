#line 2 "C:\\MyProjects\\engine8\\IGraph\\IGraph.cpp"
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdarg.h>
#include <d3d8.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "C_string.h"
#include "IGraph\ITexture.h"

                              //names from LS3D publics
unsigned int m_AlphaRefValue = 32;     //LS3DF 0x100a9948 (0x100a994c: not known yet)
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

C_string m_AppName;                //LS3DF 0x101c5420
HWND m_MainHWnd;                   //LS3DF 0x101c5458
unsigned int m_MouseMode;          //LS3DF 0x101c5468
D3DVIEWPORT8 m_D3DViewPort8;       //LS3DF 0x101c5590
IGRAPH_INIT_DESC m_InitDesc;       //LS3DF 0x101c55bc
unsigned char m_ReadKeysBuffer[64];   //LS3DF 0x101c55f8, keys set by DefineKeys
unsigned int m_HardwareCaps;       //LS3DF 0x101c563c
D3DFORMAT m_TexturePixelFormat;    //LS3DF 0x101c5638
D3DFORMAT m_DXTTexturePixelFormat; //LS3DF 0x101c540c, 0 = no DXT format
IDirectInputDevice8 *m_pDIMouse8;  //LS3DF 0x101c595c
bool m_MouseInitIsOK;              //LS3DF 0x101c59b2
unsigned int m_InternalTimer;      //LS3DF 0x101c52b8
CRITICAL_SECTION m_TextureManagerCriticalSection;  //LS3DF 0x101c52a0
C_list<ITexture*> m_UncachedTextureList;  //LS3DF 0x101c5438
C_list<ITexture*> m_CachedTextureList;    //LS3DF 0x101c5448
VERTEX_FORMAT m_CurrVertexFormat;  //LS3DF 0x101c5480
unsigned long m_TransVS;           //LS3DF 0x101c59b4
unsigned long m_LVertexVS;         //LS3DF 0x101c59b8
unsigned long m_LVertex2VS;        //LS3DF 0x101c59bc
unsigned char m_KeyboardData[256]; //LS3DF 0x101c5300, DirectInput keyboard state
IDirectInputDevice8 *m_pDIKeyboard8;  //LS3DF 0x101c5434
DIMOUSESTATE m_MouseData;          //LS3DF 0x101c56f0
IDirect3DDevice8 *m_pD3DDevice8;   //LS3DF 0x101c597c
bool m_KeyboardInitIsOK;           //LS3DF 0x101c59b1
bool m_SceneBegun;                 //LS3DF 0x101c59b3
bool m_InitIsOK;                   //LS3DF 0x101c59b0
C_list<void*> m_DlgHWndList;       //LS3DF 0x101c5424
unsigned short m_TextureUID;       //LS3DF 0x101c59ae
unsigned long m_RenderPropsStateBlock;   //LS3DF 0x101c59c0
D3DCULL m_CurrCullState;           //LS3DF 0x101c558c
D3DCULL m_CullMode;                //LS3DF 0x101c5944
FOG_STATE m_CurrFogState;          //LS3DF 0x101c5930
FOG_TYPE m_CurrFogType;            //LS3DF 0x101c55f4
float m_CurrFogEnd;                //LS3DF 0x101c55a8
float m_CurrFogStart;              //LS3DF 0x101c5968
unsigned int m_CurrFogColor;       //LS3DF 0x101c52f8
CLIP_STATE m_CurrClipState;        //LS3DF 0x101c5934
ALPHA_STATE m_CurrAlphaState;      //LS3DF 0x101c5704
                              //vertex and index buffers shared by DrawIndexedPrimitiveList (LS3D names;
                              // member names are guesses)
struct COMPLETE_VB_STRUCT{
   unsigned int unknown_00;
   IDirect3DVertexBuffer8 *vb;
   unsigned int base_index;   //first vertex of the buffer
};

struct COMPLETE_IB_STRUCT{
   unsigned int unknown_00;
   IDirect3DIndexBuffer8 *ib;
   unsigned int base_index;   //first index of the buffer
};

HWND m_ChildHWnd;                  //LS3DF 0x101c5408
IDirect3D8 *m_pD3D8;               //LS3DF 0x101c547c
unsigned int m_MaxTextureWidth;    //LS3DF 0x101c593c
unsigned int m_MaxTextureHeight;   //LS3DF 0x101c5588
D3DPRESENT_PARAMETERS m_D3DPresentParams;  //LS3DF 0x101c52c0
unsigned char m_OldKeyboardData[256];  //LS3DF 0x101c5488
COMPLETE_VB_STRUCT m_GlobalComplVBStr;  //LS3DF 0x101c55b0
COMPLETE_IB_STRUCT m_GlobalComplIBStr;  //LS3DF 0x101c5990
unsigned int m_GlobalVBPos;        //LS3DF 0x101c5978, vertices used in m_GlobalComplVBStr (name is a guess)
unsigned int m_GlobalIBPos;        //LS3DF 0x101c5410, indices used in m_GlobalComplIBStr (name is a guess)
IDirectInput8 *m_pDI8;             //LS3DF 0x101c55ac
POINT m_MousePos;                  //LS3DF 0x101c5988
bool m_LeftHandedMouse;            //LS3DF 0x101c5404
C_list<char*> m_MapsList;          //LS3DF 0x101c5708, texture folders (each ends with a backslash)
BLEND_STATE m_CurrBlendState;      //LS3DF 0x101c5474
D3DTEXTUREOP m_CurrColorOp;        //LS3DF 0x101c545c
D3DTEXTUREOP m_CurrAlphaOp;        //LS3DF 0x101c5974
D3DTEXTUREOP m_CurrColorOp1;       //LS3DF 0x101c5960
D3DTEXTUREOP m_CurrColorOp2;       //LS3DF 0x101c5964
int m_CurrZBias;                   //LS3DF 0x101c52fc
D3DTEXTUREADDRESS m_CurrAddressU;  //LS3DF 0x101c5980
D3DTEXTUREADDRESS m_CurrAddressV;  //LS3DF 0x101c5984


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
   m_GlobalVBPos = 0;
   m_GlobalIBPos = 0;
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

// LS3DF 0x1006c7c0
bool IGraph::SetTexture(ITexture *tex){
   if(!tex)
      return (m_pD3DDevice8->SetTexture(0, NULL) >= 0) ? true : false;
   IDirect3DTexture8 *d3d_tex = tex->d3d_texture;
   return (m_pD3DDevice8->SetTexture(0, d3d_tex) >= 0) ? true : false;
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

// LS3DF 0x1006cc50
void IGraph::Clear(unsigned int color, float z, unsigned int flags){
   unsigned int d3d_flags = 0;
   if(flags&1)
      d3d_flags = D3DCLEAR_TARGET;
   if(flags&2)
      d3d_flags |= D3DCLEAR_ZBUFFER;
   if(m_HardwareCaps&0x10)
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
   m_CurrFogState = (FOG_STATE)0;
   m_CurrFogType = (FOG_TYPE)0;
   m_CurrFogEnd = 300.0f;
   m_CurrFogStart = 0.0f;
   m_CurrFogColor = 0xffffffff;
   m_CurrClipState = (CLIP_STATE)1;
   m_CurrAlphaState = (ALPHA_STATE)0;
   m_CurrBlendState = (BLEND_STATE)0;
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

// LS3DF 0x1006e740
LS3D_RESULT IGraph::SetViewPort(LS3D_VIEWPORT *vp){
   m_D3DViewPort8 = *(D3DVIEWPORT8*)vp;
   return SUCCEEDED(m_pD3DDevice8->SetViewport(&m_D3DViewPort8)) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x1006ff00
C_string &C_string::operator =(const char *s){
   C_str_base *new_base = NULL;
   if(s){
      int len = strlen(s);
      new_base = new(len) C_str_base(s, len);
   }
   if(base)
      base->Release();
   base = new_base;
   return *this;
}

//----------------------------

// LS3DF 0x1006ff80
C_string C_string::operator +(const char *s) const{
   if(!base)
      return C_string(s);
   int len = strlen(s);
   C_string ret;
   ret.base = new(base->size + len) C_str_base(base->str, s, base->size, len);
   return ret;
}

//----------------------------

// LS3DF 0x10070100
char &C_string::operator [](int i){
   if(base->ref != 1){
      C_str_base *new_base = new(base->size) C_str_base(base->str, base->size);
      base->Release();
      base = new_base;
   }
   return base->str[i];
}

//----------------------------

// LS3DF 0x10070520
int IGraph::BPP(){
   return m_InitDesc.bpp;
}

//----------------------------
                              //one 8-bit channel of a 32-bit pixel
#define RLE_PIXEL(p) ((*(p) & mask) >> shift)

                              //RLE-compress one channel (mask, shift) of num_pixels pixels into dst; a block is
                              // a count byte (n - 1: n equal pixels follow as one byte; -n: n different pixels
                              // follow) and its data; return the size of the compressed data
//not 100%: same code shape, but other register roles (LS3DF keeps num_pixels in ebx, mask in ebp, shift in
// edi; we keep num_pixels in ecx, mask in edx, shift in ebp)
// LS3DF 0x100706d0
short RLE8Encode(unsigned int *src, unsigned char *dst, int num_pixels, unsigned int mask, unsigned int shift){
   int size = 0;
   while(num_pixels > 0){
      if(!(num_pixels > 2 && RLE_PIXEL(src) == RLE_PIXEL(src + 1) && RLE_PIXEL(src + 2) == RLE_PIXEL(1 + src))){
                              //different pixels, up to the next 3 equal ones
         int run;
         for(run = 1; run < num_pixels; run++){
            if(num_pixels - run > 2 && RLE_PIXEL(src + run) == RLE_PIXEL(src + run + 1) &&
               RLE_PIXEL(src + run + 1) == RLE_PIXEL(src + run + 2))
               break;
            if(run >= 127)
               break;
         }
         *dst++ = (unsigned char)-run;
         ++size;
         if(run > 0){
            num_pixels -= run;
            size = size + run;
            for(int i = run; i; i--){
               *dst++ = (unsigned char)RLE_PIXEL(src);
               ++src;
            }
         }
      }else{
                              //repeated pixels
         int run = 2;
         while(run < num_pixels && RLE_PIXEL(src + run - 1) == RLE_PIXEL(src + run) && run < 127)
            ++run;
         dst[0] = (unsigned char)(run - 1);
         dst[1] = (unsigned char)RLE_PIXEL(src);
         src = src + run;
         size = size + 2;
         num_pixels = num_pixels - run;
         dst = dst + 2;
      }
   }
   return (short)size;
}

//----------------------------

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
                              //add a copy of dir (with '\\' at the end) to list; with recursive also all its
                              // subfolders
//not 100%: the stores name[len] use [edi+esi] instead of LS3DF's [esi+edi] (2 bytes)
// LS3DF 0x100723e0
LS3D_RESULT m_AddNameToList(C_list<char*> *list, const char *dir, bool recursive){
   int len = strlen(dir);
   char *name = new char[len + 2];
   if(!name){
      dbgPrintf(" !! Out of memory !! \tI3D_driver::m_AddNameToList()");
      return I3DERR_OUTOFMEM;
   }
   strcpy(name, dir);
   if(dir[len - 1] != '\\'){
      name[len] = '\\';
      name[len + 1] = 0;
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

// LS3DF 0x10072710
bool IGraph::SetGammaRamp(LS3DGAMMARAMP *ramp, unsigned int flags){
   if(!(m_HardwareCaps&0x20))
      return false;
   m_pD3DDevice8->SetGammaRamp(flags ? D3DSGR_CALIBRATE : D3DSGR_NO_CALIBRATION, (D3DGAMMARAMP*)ramp);
   return true;
}

//----------------------------

// LS3DF 0x10072750
bool IGraph::GetGammaRamp(LS3DGAMMARAMP *ramp){
   if(!(m_HardwareCaps&0x20))
      return false;
   m_pD3DDevice8->GetGammaRamp((D3DGAMMARAMP*)ramp);
   if(m_HardwareCaps&0x40){
      for(int i = 256; i--; ){
         ramp->red[i] |= ramp->red[i] << 8;
         ramp->green[i] |= ramp->green[i] << 8;
         ramp->blue[i] |= ramp->blue[i] << 8;
      }
   }
   return true;
}
