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
                              //render state caches; type names from LS3D publics, value names are ours
enum FOG_STATE{
   FOGSTATE_OFF,
   FOGSTATE_ON,
};
enum FOG_TYPE{
   FOGTYPE_LINEAR,            //D3DFOG_LINEAR
   FOGTYPE_EXP,               //D3DFOG_EXP
   FOGTYPE_EXP2,              //D3DFOG_EXP2
};
enum CLIP_STATE{
   CLIPSTATE_OFF,
   CLIPSTATE_ON,
};
enum ALPHA_STATE{
   ALPHASTATE_OFF,            //no blending, no alpha test
   ALPHASTATE_BLEND,          //blending, alpha test with reference 1
   ALPHASTATE_BLEND_ALL,      //blending, alpha test with reference 0
   ALPHASTATE_TEST,           //no blending, alpha test with m_AlphaRefValue
};
enum BLEND_STATE{
   BLENDSTATE_ALPHA,          //source alpha, inverse source alpha
   BLENDSTATE_ADD_ALPHA,      //source alpha, one
   BLENDSTATE_ADD,            //one, one
   BLENDSTATE_MODULATE,       //destination color, zero
   BLENDSTATE_MODULATE2X,     //destination color, source color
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
extern unsigned int m_ProblemFlags;     //IGPROB_...
                              //bits of m_ProblemFlags, set by IGraph::Init for devices with known problems (names
                              // are ours)
#define IGPROB_ALWAYS_CLIP    0x002       //every visual is clipped (FRMF_CLIP)
#define IGPROB_NO_MODULATE2X  0x004       //no D3DTOP_MODULATE2X (m_Modulate2X)
#define IGPROB_NO_DXT         0x008       //don't use DXT textures
#define IGPROB_NO_BLEND_FACTOR 0x010      //no D3DTOP_BLENDFACTORALPHA
#define IGPROB_NO_BLEND_CURRENT 0x020     //no D3DTOP_BLENDCURRENTALPHA
#define IGPROB_NO_ADD         0x040       //no D3DTOP_ADD
#define IGPROB_NO_FOG         0x080       //renderState[RS_FOG] stays off
#define IGPROB_DIV_BY_4       0x100       //SetState divides RS_PROJECTOR_54 and RS_SHADOW_55 by 4 (rounded up)
extern D3DTEXTUREOP m_Modulate2X;   //D3DTOP_MODULATE if the device has no MODULATE2X

//----------------------------
// Render state helpers: inline, so the callers inline them up to VC6's inline budget; the out-of-line copies
// are at the LS3DF addresses below.

extern unsigned int m_AlphaRefValue;   //IGraph.cpp; alpha reference for ALPHASTATE_TEST (LS3D name)
extern unsigned int m_HardwareCaps;    //IGraph.cpp, HWCAPS_...
                              //bits of m_HardwareCaps, set by IGraph::Init (names are ours)
#define HWCAPS_HW_TRANSFORM   0x01        //hardware T&L is used
#define HWCAPS_TABLE_FOG      0x04        //table fog (FOG_MODE_STATE); LS3DF's Init never sets it
#define HWCAPS_DXT_TEXTURES   0x08        //DXT1 or DXT3 textures are available
#define HWCAPS_STENCIL        0x10        //the z-buffer has stencil bits
#define HWCAPS_GAMMA          0x20        //D3DCAPS2_FULLSCREENGAMMA
#define HWCAPS_GAMMA_8BIT     0x40        //the gamma ramp has only values up to 0xff
#define HWCAPS_SINGLEPASS     0x80        //single pass rendering (else IGINIT_MULTIPASS)
extern float Float128;        //T&l.cpp

                              //IGraph.cpp; free the video memory buffers, reset the device (reset = true) and
                              // create the vertex shaders and the default render state block again
LS3D_RESULT ResetDevice(bool reset);
                              //fog mode render state: table fog if the hardware has it (HWCAPS_TABLE_FOG)
#define FOG_MODE_STATE ((m_HardwareCaps&HWCAPS_TABLE_FOG) ? D3DRS_FOGTABLEMODE : D3DRS_FOGVERTEXMODE)

                              //bits of a float (Insanity3D: IGraph2\Igraph_i.h)
inline int FloatAsInt(float f){
   return *(DWORD*)&f;
}

                              //invented, never compiled (layout padding, user 2026-11-29): front-end (IL) size
                              // before the render state helpers, so that their out-of-line copies come at
                              // LS3DF's place (docs/layout-matching.md, "padding")
inline void LayoutPadRenderState(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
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
                              //set D3DRS_CLIPPING if the clip state changed; clipping is on for state 1
// LS3DF 0x100333d0
inline void setNewClipState(CLIP_STATE state){

   if(m_CurrClipState != state){
      m_CurrClipState = state;
      if(state == CLIPSTATE_ON)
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
      case ALPHASTATE_OFF:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
         break;
      case ALPHASTATE_BLEND:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 1);
         break;
      case ALPHASTATE_TEST:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, m_AlphaRefValue);
         break;
      case ALPHASTATE_BLEND_ALL:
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
      case BLENDSTATE_ALPHA:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
         break;
      case BLENDSTATE_ADD_ALPHA:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
         break;
      case BLENDSTATE_ADD:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
         break;
      case BLENDSTATE_MODULATE:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
         break;
      case BLENDSTATE_MODULATE2X:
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

                              //for FOGTYPE_EXP and FOGTYPE_EXP2 start is the density
// LS3DF 0x1004e390
inline void setNewFogState(FOG_STATE state, FOG_TYPE type, float start, float end, unsigned int color){
   if(m_CurrFogState != state){
      m_CurrFogState = state;
      if(state == FOGSTATE_ON)
         m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
      else{
         m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
         return;
      }
   }else
   if(state == FOGSTATE_OFF)
      return;

   if(m_CurrFogType != type){
      m_CurrFogType = type;
      switch(type){
      case FOGTYPE_LINEAR:
         m_pD3DDevice8->SetRenderState(FOG_MODE_STATE, D3DFOG_LINEAR);
         break;
      case FOGTYPE_EXP:
         m_pD3DDevice8->SetRenderState(FOG_MODE_STATE, D3DFOG_EXP);
         break;
      case FOGTYPE_EXP2:
         m_pD3DDevice8->SetRenderState(FOG_MODE_STATE, D3DFOG_EXP2);
         break;
      }
   }
   switch(m_CurrFogType){
   case FOGTYPE_LINEAR:
      if(!IsAbsMrgZero(m_CurrFogEnd - end)){
         m_CurrFogEnd = end;
         m_pD3DDevice8->SetRenderState(D3DRS_FOGEND, FloatAsInt(end));
      }
      if(!IsAbsMrgZero(m_CurrFogStart - start)){
         m_CurrFogStart = start;
         m_pD3DDevice8->SetRenderState(D3DRS_FOGSTART, FloatAsInt(start));
      }
      break;
   case FOGTYPE_EXP:
   case FOGTYPE_EXP2:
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

                              //invented, never compiled (layout padding): SetVertexFormat's copy after
                              // I3D_lensflare::LoadImage as in LS3DF
inline void LayoutPadVertexFormat(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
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

#endif   //!GHIDRA_TYPES

#endif
