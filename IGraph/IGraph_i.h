// IGraph internals shared by the graphics and 3D code (LS3DF.dll, game 1.2). The file name is a guess (Insanity3D
// has IGraph2\Igraph_i.h). Global and function names from LS3D publics; enum value names are not known.

#ifndef __IGRAPH_I_H
#define __IGRAPH_I_H

#include <windows.h>
#include <d3d8.h>
#include "LS3D.h"
#include "C_list.h"
#include "IGraph\IGraph.h"

#ifndef GHIDRA_TYPES
class ITexture;
#endif

                              //from Insanity3D's Igraph_i.h: empty in the release build
#define CHECK_D3D_RESULT(text, hr)

enum VERTEX_FORMAT{
   VF_LVERTEX,                //vertex shader m_LVertexVS
   VF_LVERTEX2,               //vertex shader m_LVertex2VS
   VF_UNKNOWN_2,              //FVF D3DFVF_DIFFUSE
   VF_UNKNOWN_3,              //FVF D3DFVF_DIFFUSE | D3DFVF_TEX1
   VF_TLVERTEX,               //FVF D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1
   VF_TLVERTEX2,              //FVF D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX2
   VF_TRANS,                  //vertex shader m_TransVS
};

                              //transformed vertex for VF_TLVERTEX; field names are guesses
struct TLVERTEX{
   float x, y, z, rhw;
   unsigned int diffuse, specular;
   float u, v;
};

                              //transformed vertex for VF_TLVERTEX2 (struct names are guesses)
struct TLVERTEX2{
   float x, y, z, rhw;
   unsigned int diffuse, specular;
   float u, v;
   float u2, v2;
};

#ifndef GHIDRA_TYPES
                              //render state caches; type names from LS3D publics, values not known
                              //empty enums are not valid C (Ghidra parser)
enum FOG_STATE{
};
enum FOG_TYPE{
};
enum CLIP_STATE{
};
enum ALPHA_STATE{
};
enum BLEND_STATE{
};

                              //IGraph.cpp; current render states, reset by IGraph::ResetRenderProps
extern D3DCULL m_CurrCullState, m_CullMode;
extern FOG_STATE m_CurrFogState;
extern FOG_TYPE m_CurrFogType;
extern float m_CurrFogStart, m_CurrFogEnd;
extern unsigned int m_CurrFogColor;
extern CLIP_STATE m_CurrClipState;
extern ALPHA_STATE m_CurrAlphaState;
extern BLEND_STATE m_CurrBlendState;
extern D3DTEXTUREOP m_CurrColorOp, m_CurrAlphaOp, m_CurrColorOp1, m_CurrColorOp2;
extern int m_CurrZBias;
extern unsigned int m_CurrZCompare;
extern D3DTEXTUREADDRESS m_CurrAddressU, m_CurrAddressV;

                              //IGraph.cpp
extern IGRAPH_INIT_DESC m_InitDesc;
extern HWND m_MainHWnd, m_ChildHWnd;
extern IDirect3DDevice8 *m_pD3DDevice8;
extern D3DVIEWPORT8 m_D3DViewPort8;
extern D3DFORMAT m_TexturePixelFormat, m_DXTTexturePixelFormat;
extern D3DFORMAT m_Alpha1TexturePixelFormat, m_AlphaTexturePixelFormat, m_TrueColorTexturePixelFormat,
   m_DXTAlphaTexturePixelFormat;
extern unsigned int m_MaxTextureWidth, m_MaxTextureHeight;
extern bool m_SceneBegun;
extern VERTEX_FORMAT m_CurrVertexFormat;
extern unsigned long m_TransVS, m_LVertexVS, m_LVertex2VS;
extern unsigned int m_TotalFrameCounter;
extern CRITICAL_SECTION m_TextureManagerCriticalSection;
extern bool m_TextureManagerThreadCanRun; //false = TextureManagerProc ends
extern C_list<ITexture*> m_UncachedTextureList, m_CachedTextureList;
extern unsigned int m_ProblemFlags;
extern D3DTEXTUREOP m_Modulate2X;   //D3DTOP_MODULATE if the device has no MODULATE2X

//----------------------------
// LS3DF 0x1000ae50
inline void SetVertexFormat(VERTEX_FORMAT vf){
   if(m_CurrVertexFormat != vf){
      m_CurrVertexFormat = vf;
      switch(vf){
      case VF_LVERTEX: m_pD3DDevice8->SetVertexShader(m_LVertexVS); break;
      case VF_LVERTEX2: m_pD3DDevice8->SetVertexShader(m_LVertex2VS); break;
      case VF_UNKNOWN_2: m_pD3DDevice8->SetVertexShader(D3DFVF_DIFFUSE); break;
      case VF_UNKNOWN_3: m_pD3DDevice8->SetVertexShader(D3DFVF_DIFFUSE | D3DFVF_TEX1); break;
      case VF_TLVERTEX:
         m_pD3DDevice8->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
         break;
      case VF_TLVERTEX2:
         m_pD3DDevice8->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX2);
         break;
      case VF_TRANS: m_pD3DDevice8->SetVertexShader(m_TransVS); break;
      }
   }
}

//----------------------------
// Render state helpers: inline, so the callers inline them up to VC6's inline budget; the out-of-line copies
// are at the LS3DF addresses below.

extern unsigned int m_AlphaRefValue;   //IGraph.cpp; alpha reference for ALPHA_STATE 3 (LS3D name)
extern unsigned int m_HardwareCaps;    //IGraph.cpp
extern float Float128;        //T&l.cpp

                              //IGraph.cpp; free the video memory buffers, reset the device (reset = true) and
                              // create the vertex shaders and the default render state block again
LS3D_RESULT ResetDevice(bool reset);
                              //fog mode render state: table fog if the hardware has it (m_HardwareCaps bit 4)
#define FOG_MODE_STATE ((m_HardwareCaps&4) ? D3DRS_FOGTABLEMODE : D3DRS_FOGVERTEXMODE)

                              //bits of a float (Insanity3D: IGraph2\Igraph_i.h)
inline int FloatAsInt(float f){
   return *(DWORD*)&f;
}

//----------------------------
                              //set D3DRS_CLIPPING if the clip state changed; clipping is on for state 1
// LS3DF 0x100333d0
inline void setNewClipState(CLIP_STATE state){

   if(m_CurrClipState != state){
      m_CurrClipState = state;
      if(state == (CLIP_STATE)1)
         m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, TRUE);
      else
         m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, FALSE);
   }
}

//----------------------------
                              //set alpha blending and alpha test if the alpha state changed
// LS3DF 0x1000aa30
inline void setNewAlphaState(ALPHA_STATE state){

   if(m_CurrAlphaState != state){
      m_CurrAlphaState = state;
      switch(state){
      case 0:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
         break;
      case 1:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 1);
         break;
      case 3:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, m_AlphaRefValue);
         break;
      case 2:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 0);
         break;
      }
   }
}

//----------------------------
                              //set the source and destination blend factors if the blend state changed
// LS3DF 0x1000ab40
inline void setNewBlendState(BLEND_STATE state){

   if(m_CurrBlendState != state){
      m_CurrBlendState = state;
      switch(state){
      case 0:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
         break;
      case 1:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
         break;
      case 2:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
         break;
      case 3:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
         break;
      case 4:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
         break;
      }
   }
}

//----------------------------
                              //set the color operation of texture stage 0 if it changed
// LS3DF 0x1000ac30
inline void setNewColorOp(D3DTEXTUREOP op){
   if(m_CurrColorOp != op){
      m_CurrColorOp = op;
      m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLOROP, op);
   }
}

//----------------------------
                              //set the alpha operation of texture stage 0 if it changed
// LS3DF 0x1000ac60
inline void setNewAlphaOp(D3DTEXTUREOP op){
   if(m_CurrAlphaOp != op){
      m_CurrAlphaOp = op;
      m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAOP, op);
   }
}


//----------------------------
                              //set the D3D cull mode if it changed; D3DCULL_CCW uses m_CullMode
// LS3DF 0x10029ef0
inline void setNewCullState(D3DCULL cull){

   if(m_CurrCullState != cull){
      m_CurrCullState = cull;
      if(cull == D3DCULL_CCW)
         m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, m_CullMode);
      else
         m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, cull);
   }
}

//----------------------------
                              //set the color operation of texture stage 1 if it changed (the early return
                              // gives LS3DF's registers in the callers, docs/codegen.md)
// LS3DF 0x10029f30
inline void setNewColorOp1(D3DTEXTUREOP op){
   if(m_CurrColorOp1 == op)
      return;
   m_CurrColorOp1 = op;
   m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLOROP, op);
}

//----------------------------
                              //set the z compare if it changed: 0 = always, else less or equal (as
                              // IGraph::SetState(DXS_ZCOMPARE); name is ours)
inline void setNewZCompare(unsigned int value){
   if(m_CurrZCompare != value){
      m_CurrZCompare = value;
      m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, value ? D3DCMP_LESSEQUAL : D3DCMP_ALWAYS);
   }
}

//----------------------------
                              //set D3DRS_ZBIAS if it changed
// LS3DF 0x100659f0
inline void setNewZBias(int bias){
   if(m_CurrZBias != bias){
      m_CurrZBias = bias;
      m_pD3DDevice8->SetRenderState(D3DRS_ZBIAS, bias);
   }
}

//----------------------------

                              //FOG_STATE: 0 = off, 1 = on; FOG_TYPE: 0 = linear, 1 = exp, 2 = exp2 (D3D values
                              // 3, 1, 2; enum value names not known)
// LS3DF 0x1004e390
inline void setNewFogState(FOG_STATE state, FOG_TYPE type, float start, float end, unsigned int color){
   if(m_CurrFogState != state){
      m_CurrFogState = state;
      if(state == 1)
         m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
      else{
         m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
         return;
      }
   }else
   if(!state)
      return;

   if(m_CurrFogType != type){
      m_CurrFogType = type;
      switch(type){
      case 0:
         m_pD3DDevice8->SetRenderState(FOG_MODE_STATE, D3DFOG_LINEAR);
         break;
      case 1:
         m_pD3DDevice8->SetRenderState(FOG_MODE_STATE, D3DFOG_EXP);
         break;
      case 2:
         m_pD3DDevice8->SetRenderState(FOG_MODE_STATE, D3DFOG_EXP2);
         break;
      }
   }
   switch(m_CurrFogType){
   case 0:
      if(!IsAbsMrgZero(m_CurrFogEnd - end)){
         m_CurrFogEnd = end;
         m_pD3DDevice8->SetRenderState(D3DRS_FOGEND, FloatAsInt(end));
      }
      if(!IsAbsMrgZero(m_CurrFogStart - start)){
         m_CurrFogStart = start;
         m_pD3DDevice8->SetRenderState(D3DRS_FOGSTART, FloatAsInt(start));
      }
      break;
   case 1:
   case 2:
                              //exp fog: start is the density
      if(!IsAbsMrgZero(m_CurrFogStart - start)){
         m_CurrFogStart = start;
         m_pD3DDevice8->SetRenderState(D3DRS_FOGDENSITY, FloatAsInt(start));
      }
      break;
   }
   if(m_CurrFogColor != color){
      m_CurrFogColor = color;
      m_pD3DDevice8->SetRenderState(D3DRS_FOGCOLOR, color);
   }
}

#endif   //!GHIDRA_TYPES

#endif
