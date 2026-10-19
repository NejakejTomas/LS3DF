#line 2 "C:\\MyProjects\\engine8\\IGraph\\IGraph.cpp"
#include <windows.h>
#include <mmsystem.h>
#include <d3d8.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "C_string.h"
#include "IGraph\ITexture.h"

                              //names from LS3D publics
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
   return SUCCEEDED(m_pD3DDevice8->SetViewport(&m_D3DViewPort8)) ? I3D_OK : I3DERR_UNKNOWN_80000005;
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
