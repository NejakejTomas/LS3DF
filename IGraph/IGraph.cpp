#line 2 "C:\\MyProjects\\engine8\\IGraph\\IGraph.cpp"
#include <windows.h>
#include <mmsystem.h>
#include <d3d8.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "C_string.h"

                              //names from LS3D publics
unsigned int m_TotalFrameCounter = 1;  //LS3DF 0x100a9954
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
