#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "I3D\I3d_material.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_sound.h"
#include "I3D\I3d_dummy.h"
#include "I3D\I3d_user.h"
#include "I3D\I3d_model.h"
#include "I3D\I3d_joint.h"
#include "I3D\I3d_volume.h"
#include "I3D\I3d_occluder.h"
#include "I3D\I3d_area.h"
#include "I3D\I3d_target.h"
#include "I3D\I3d_shadow.h"
#include "I3D\I3d_landscape.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_lit_object.h"
#include "I3D\I3d_morph.h"
#include "I3D\I3d_singlemorph.h"
#include "I3D\I3d_projector.h"
#include "I3D\I3d_mirror.h"
#include "I3D\I3d_pose.h"
#include "I3D\I3d_animation.h"
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "ISnd\IS_driver.h"

void AtExitClipper();         //clipping.cpp

                              //names from LS3D publics
int driverTickTime;           //LS3DF 0x100bffc4
I3D_frame *pFFLastUp_;        //LS3DF 0x100afba4
unsigned char PixelFormatSearchFlags = 0; //LS3DF 0x100c0008, not used
bool I3DIsInit = false;       //LS3DF 0x100c0009; explicitly initialized: LS3DF has it after the other globals
I3D_stats_volume volumeStats; //LS3DF 0x100afb84
int OFFD_ListSize;            //LS3DF 0x100bfc9c
                              //not used in LS3DF (hash-fitted name)
int unused_frames;            //LS3DF 0x100bfc74
                              //here, not in I3d_frame.cpp: LS3D and LS3DF have them among this object's globals
I3D_frame **OFFD_pFrameList;  //LS3DF 0x100bfc6c
int OFFD_ListUsed;            //LS3DF 0x100bfd9c
I3D_frame *pFFRoot;           //LS3DF 0x100bfc68
                              //materials of the debug icons (LS3D publics); LS3DF creates none, Close
                              // releases them
// LS3DF 0x10015530 `dynamic initializer for 'IconMaterialList''
C_list<I3D_material*> IconMaterialList(0x20);   //LS3DF 0x100bffb0
// LS3DF 0x10015580 `dynamic initializer for 'TLVertList''
C_list<TLVERTEX> TLVertList(4);  //LS3DF 0x100bfc78, vertices for DrawTriangles, DrawText2D
// LS3DF 0x100155d0 `dynamic initializer for 'LVertList''
C_list<LVERTEX> LVertList(5); //LS3DF 0x100afb74, vertices for DrawLines, DrawTriangles, DrawText

                              //values set by SetState (name from LS3D's Ghidra database)
int renderState[NUM_RENDERSTATES];   //LS3DF 0x100bfca0

                              //LS3D publics; set by Init and SetState (place in the data section not checked)
float RSIconSize;             //LS3DF 0x100afb70
float RsNonOrthoTessellation; //LS3DF 0x100af928

                              //render frame counter (written by the render code at LS3DF 0x10062030); here, not
                              // in render.cpp: LS3D and LS3DF have them among this object's globals
unsigned int RenderNumber;    //LS3DF 0x100afc24
unsigned int RenderNumberMinus1; //LS3DF 0x100bfda0, RenderNumber - 1

                              //RS_PROJECTOR_54 and RS_SHADOW_55 values; names not known: chosen so that their
                              // .bss hash puts them at LS3DF's place (tools/bss_hash.py)
int RSProjValue;              //LS3DF 0x100bfc70
int RsShadowNum;                 //LS3DF 0x100afba8

                              //D3DRS_ZENABLE value with RS_USEZB on (LS3D public)
unsigned int ZBufferEnable = D3DZB_TRUE;  //LS3DF 0x100a69d8

                              //material with the font texture for DrawText, DrawText2D (name is a guess);
                              // explicitly initialized: LS3DF has it after I3DIsInit
static I3D_material *font_material = NULL;  //LS3DF 0x100c000c

//----------------------------

// LS3DF 0x10015620
I3D_driver::I3D_driver():
   lm_textures(0x20),
   landscapes(0x20),
   sound_fade_sectors(0x20),
   sounds(0x20),
   scenes(0x20)
{
   next_emitor_id = 0;
}

//----------------------------

// LS3DF 0x10015670
I3D_driver::~I3D_driver(){
   if(I3DIsInit)
      dbgPrintf("!! I3D_driver was initialised, but not closed");
   AtExitClipper();
}

//----------------------------

// LS3DF 0x10015730
void I3D_driver::Tick(int time){
   driverTickTime += time;
}

//----------------------------

// LS3DF 0x10015750
int I3D_driver::GetTickTime() const{
   return driverTickTime;
}

//----------------------------

// LS3DF 0x10015760
LS3D_RESULT I3D_driver::Init(unsigned int flags){
   unknown_04 = flags;
   driverTickTime = 0;
   memset(renderState, 0, sizeof(renderState));
                              //default render states
   renderState[RS_CLEAR] = 1;
   renderState[RS_CLEAR_ZB] = 1;
   renderState[RS_USEZB] = 1;
   renderState[RS_LOADMIPMAP] = 1;
   renderState[RS_DRAWVISUALS] = 1;
   renderState[RS_UNKNOWN_32] = 1;
   renderState[RS_UNKNOWN_26] = 1;
   renderState[RS_MIPMAP] = 2;
   renderState[RS_LINEARFILTER] = 1;
   renderState[RS_UNKNOWN_1] = 1;
   renderState[RS_DITHER] = 1;
   renderState[RS_LMTRUECOLOR] = 1;
   renderState[RS_LMDITHER] = 1;
   renderState[RS_LM_AA_RATIO] = 1;
   renderState[RS_TEXTUREDITHER] = 1;
   renderState[RS_UNKNOWN_38] = -1;
   renderState[RS_LOD_SCALE] = FloatAsInt(1.0f);
   renderState[RS_UNKNOWN_39] = 1;
   if(!(m_ProblemFlags&IGPROB_NO_FOG))
      renderState[RS_FOG] = 1;
                              //with this flag SetState divides RS_PROJECTOR_54 and RS_SHADOW_55 by 4 (rounded up)
   unsigned int div_by_4 = m_ProblemFlags&IGPROB_DIV_BY_4;
   renderState[RS_FREE_VRAM_VB] = FloatAsInt(1.0f);
   RSProjValue = div_by_4 ? 2 : 8;
   renderState[RS_PROJECTOR_OFFSET] = FloatAsInt(.001f);
   renderState[RS_TEXTURECOMPRESS] = 1;
   renderState[RS_USESHADOWS] = 1;
   renderState[RS_UNKNOWN_45] = 1;
   renderState[RS_UNKNOWN_48] = 1;
   renderState[RS_FF_TREE] = 1;
   renderState[RS_ICON_SIZE] = 100;
   RSIconSize = 1.0f;
   renderState[RS_UNKNOWN_51] = 1;
   renderState[RS_NONORTHO_TESSELLATION] = 50;
   RsNonOrthoTessellation = .02f;
   renderState[RS_PROJECTOR_54] = 8;
   renderState[RS_UNKNOWN_59] = 1;
   renderState[RS_SHADOW_55] = 3;
   renderState[RS_SHADOW_OFFSET] = FloatAsInt(.001f);
   RsShadowNum = div_by_4 ? 1 : 3;

   Close();
   I3DIsInit = true;
   initRender();
   pFFRoot = NULL;
   pFFLastUp_ = NULL;
   font_material = m_GetSysIconFromRes(125);
   if(!(m_InitDesc.flags&IGINIT_VERBOSE))
      dbg_log_disabled = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10015930
LS3D_RESULT I3D_driver::Close(){
   closeRender();
   I3D_material **mats = IconMaterialList.begin();
   for(int i = IconMaterialList.size(); i; i--, mats++){
      if(*mats){
         (*mats)->Release();
         *mats = NULL;
      }
   }
   IconMaterialList.clear();
   if(font_material){
      font_material->Release();
      font_material = NULL;
   }
   I3DIsInit = false;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100159b0
LS3D_RESULT I3D_driver::GetStats(I3DSTATSINDEX index, void *data){
   if(data){
      switch(index){
      case I3DSTATS_VOLUME:
         *(I3D_stats_volume*)data = volumeStats;
         return I3D_OK;
      case I3DSTATS_RENDER: return I3DERR_UNSUPPORTED;
      case I3DSTATS_SCENE: return I3DERR_UNSUPPORTED;
      case I3DSTATS_VIDEO: return I3DERR_UNSUPPORTED;
      case I3DSTATS_MEMORY: return I3DERR_UNSUPPORTED;
      case I3DSTATS_SOUND: return I3DERR_UNSUPPORTED;
      case I3DSTATS_BSP: return I3DERR_UNSUPPORTED;
      default:
         dbgPrintf("!! Invalid index:%d  I3D_driver::GetStats()", index);
      }
   }
   return I3DERR_INVALIDPARAMS;
}

//----------------------------

// LS3DF 0x10015a20
LS3D_RESULT I3D_driver::SetState(I3D_RENDERSTATE state, int value){
   if(state >= NUM_RENDERSTATES){
      dbgPrintf("!! Invalid parameter  state:%u  I3D_driver::SetState()", state);
      return I3DERR_INVALIDPARAMS;
   }
   switch(state){
   case RS_LINEARFILTER:
      if(!value){
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MINFILTER, D3DTEXF_POINT);
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MAGFILTER, D3DTEXF_POINT);
      }else{
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
      }
      break;
   case RS_MIPMAP:
      switch(value){
      case 0:
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MIPFILTER, D3DTEXF_NONE);
         break;
      case 1:
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MIPFILTER, D3DTEXF_POINT);
         break;
      case 2:
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
         break;
      }
      break;
   case RS_USEZB:
      m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, value ? ZBufferEnable : D3DZB_FALSE);
      break;
   case RS_USEWB:
      ZBufferEnable = value ? D3DZB_USEW : D3DZB_TRUE;
      if(renderState[RS_USEZB])
         m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, ZBufferEnable);
      break;
   case RS_DITHER:
      m_pD3DDevice8->SetRenderState(D3DRS_DITHERENABLE, value);
      break;
   case RS_MIPMAP_LODBIAS:
      m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MIPMAPLODBIAS, value);
      m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MIPMAPLODBIAS, value);
      break;
   case RS_WIREFRAME:
      if(!value)
         m_pD3DDevice8->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
      else
         m_pD3DDevice8->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
      break;
   case RS_DRAWVISUALS:
      if(value)
         RecomputeAllGeometry = true;
      break;
   case RS_FOG:
      if(value && (m_ProblemFlags&IGPROB_NO_FOG))
         return I3D_OK;
      break;
   case RS_LOD_SCALE:
                              //empty check (LS3D prints an error for a negative value); it gives the case
                              // its own jump table entry, as in LS3DF
      if(*(float*)&value < 0.0f){
      }
      break;
   case RS_ICON_SIZE:
      RSIconSize = (float)value * .01f;
      break;
   case RS_NONORTHO_TESSELLATION:
      RsNonOrthoTessellation = 1.0f / (float)value;
      break;
   case RS_SHADOW_55:
      RsShadowNum = (m_ProblemFlags&IGPROB_DIV_BY_4) ? (value + 3) / 4 : value;
      break;
   case RS_PROJECTOR_54:
      RSProjValue = (m_ProblemFlags&IGPROB_DIV_BY_4) ? (value + 3) / 4 : value;
      break;
   case RS_FREE_VRAM_VB:
      if(value == 666){
         cVBMan.m_FreeAllVRAMVBuffers();
         return I3D_OK;
      }
      break;
   }
   renderState[state] = value;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10015e50
int I3D_driver::GetState(I3D_RENDERSTATE state) const{
   if(state >= NUM_RENDERSTATES){
      dbgPrintf("!! Invalid parameter state:%u  I3D_driver::GetState()", state);
      return 0;
   }
   return renderState[state];
}

//----------------------------

                              //span (min x, max x) of each line of the rasterized face (LS3D names)
unsigned char poly[256][2];   //LS3DF 0x100bfda8

                              //add the edge (xa, ya) - (xb, yb) to the spans in poly; x in 25.7 fixed point
static inline void ScanEdge(int xa, int ya, int xb, int yb){
   if(ya == yb)
      return;
   if(yb < ya){
      int t = yb; yb = ya; ya = t;
      t = xb; xb = xa; xa = t;
   }
   int x_step = ((xb - xa) << 7) / (yb - ya);
   int x_fixed = xa << 7;
   for(int y = ya; y <= yb; y++){
      if((x_fixed >> 7) < poly[y][0])
         poly[y][0] = x_fixed >> 7;
      if((x_fixed >> 7) > poly[y][1])
         poly[y][1] = x_fixed >> 7;
      x_fixed += x_step;
   }
}

unsigned char ABuffer[256 * 256];   //LS3DF 0x100afc68
unsigned char *pABuffer = ABuffer;  //LS3DF 0x100a69dc, 256 x 256 bytes (I3D_driver::m_CreateShadowTexture)

//----------------------------

// LS3DF 0x10015e80
void I3D_driver::m_DrawFilledTrianglesSW(int *verts, I3D_triface *faces, unsigned int num_faces,
   unsigned short *dest, unsigned int pitch){

   for(unsigned int i = num_faces; i; i--, faces++){
      int x0 = verts[faces->vertex[0] * 2], y0 = verts[faces->vertex[0] * 2 + 1];
      int x1 = verts[faces->vertex[1] * 2], y1 = verts[faces->vertex[1] * 2 + 1];
      int x2 = verts[faces->vertex[2] * 2], y2 = verts[faces->vertex[2] * 2 + 1];
                              //inline assembly (all spans empty: min 0xff, max 0): LS3DF has 'lea edi, poly',
                              // which VC6 doesn't generate from C++
      __asm{
         lea edi, poly
         mov ecx, 128
         mov eax, 0x00ff00ff
         rep stosd
      }
      int min_y = y0, max_y = y0;
      if(y1 < min_y)
         min_y = y1;
      if(y2 < min_y)
         min_y = y2;
      if(y1 > max_y)
         max_y = y1;
      if(y2 > max_y)
         max_y = y2;

      ScanEdge(x0, y0, x1, y1);
      ScanEdge(x1, y1, x2, y2);
      ScanEdge(x2, y2, x0, y0);
                              //inline assembly (fill the spans of lines min_y .. max_y - 1): aligned loop,
                              // 'rep stosd' with an odd-word check
      __asm{
         lea esi, poly
         mov eax, min_y
         mov ebx, max_y
         sub ebx, eax
         je end_fill
         mov edi, eax
         imul edi, pitch
         add edi, dest
         shl eax, 1
         add esi, eax
         ALIGN 16
      line_loop:
         push edi
         xor ecx, ecx
         xor edx, edx
         mov dl, [esi]
         mov cl, [esi+1]
         sub cl, dl
         je next_line
         shl edx, 1
         add edi, edx
         mov eax, 0xf000f000
         shr ecx, 1
         jc odd_count
         rep stosd
         jmp next_line
      odd_count:
         stosw
         je next_line
         rep stosd
      next_line:
         pop edi
         add edi, pitch
         add esi, 2
         dec ebx
         jne line_loop
      end_fill:
      }
   }
}

//----------------------------

// LS3DF 0x100160d0
void I3D_driver::m_DrawFilledTrianglesSW_BYTE(int *verts, I3D_triface *faces, unsigned int num_faces){

   for(unsigned int i = num_faces; i; i--, faces++){
      int x0 = verts[faces->vertex[0] * 2], y0 = verts[faces->vertex[0] * 2 + 1];
      int x1 = verts[faces->vertex[1] * 2], y1 = verts[faces->vertex[1] * 2 + 1];
      int x2 = verts[faces->vertex[2] * 2], y2 = verts[faces->vertex[2] * 2 + 1];
                              //inline assembly: see m_DrawFilledTrianglesSW
      __asm{
         lea edi, poly
         mov ecx, 128
         mov eax, 0x00ff00ff
         rep stosd
      }
      int min_y = y0, max_y = y0;
      if(y1 < min_y)
         min_y = y1;
      if(y2 < min_y)
         min_y = y2;
      if(y1 > max_y)
         max_y = y1;
      if(y2 > max_y)
         max_y = y2;

      ScanEdge(x0, y0, x1, y1);
      ScanEdge(x1, y1, x2, y2);
      ScanEdge(x2, y2, x0, y0);
                              //inline assembly (fill the spans of lines min_y .. max_y - 1 with 0xff)
      __asm{
         lea esi, poly
         mov eax, min_y
         mov ebx, max_y
         sub ebx, eax
         je end_fill
         mov edi, eax
         imul edi, edi, 256
         add edi, pABuffer
         shl eax, 1
         add esi, eax
         xor ecx, ecx
         xor edx, edx
         mov al, 0xff
         ALIGN 16
      line_loop:
         push edi
         mov dl, [esi]
         mov cl, [esi+1]
         sub cl, dl
         je next_line
         add edi, edx
         rep stosb
         ALIGN 4
      next_line:
         pop edi
         add edi, 256
         add esi, 2
         dec ebx
         jne line_loop
      end_fill:
      }
   }
}

//----------------------------

                              //renderState index that selects the smoothed shadow texture (name is a guess)
#define RS_SHADOW_SMOOTH      48

// LS3DF 0x10016310
LS3D_RESULT I3D_driver::m_CreateShadowTexture(S_vector2 *verts, unsigned int num_verts, I3D_triface *faces,
   unsigned int num_faces, ITexture *const tex, const I3D_bbox &bbox){

                              //vertices in texels, x, y pairs
   static C_list<int> icoords(32);   //hash-fitted name
   icoords.reserve(num_verts * 2);
   unsigned int pitch;

   if(renderState[RS_SHADOW_SMOOTH]){
                              //rasterize into pABuffer at twice the size, then average 2 x 2 samples
      unsigned short buf_size_y = tex->size_y * 2 - 1;
      unsigned short buf_size_x = tex->size_x;
                              //inline assembly: clear the used lines of pABuffer
      __asm{
         mov edi, pABuffer
         xor ecx, ecx
         mov cx, buf_size_y
         inc ecx
         imul ecx, ecx, 64
         xor eax, eax
         rep stosd
      }
      buf_size_x = buf_size_x * 2 - 1;
      float scale_x = (float)buf_size_x / (bbox.max.x - bbox.min.x);
      float scale_y = (float)buf_size_y / (bbox.max.y - bbox.min.y);
                              //inline assembly: icoords = (verts - bbox.min) * scale, rounded (fistp)
      __asm{
         mov ecx, num_verts
         mov edi, dword ptr icoords   ; icoords.data
         mov ebx, bbox
         mov esi, verts
         fld dword ptr [ebx]
         fld dword ptr [ebx+4]
         fld scale_x
         fld scale_y
         ALIGN 16
      vert_loop_1:
         fld dword ptr [esi]
         fsub st, st(4)
         fmul st, st(2)
         fistp dword ptr [edi]
         fld dword ptr [esi+4]
         fsub st, st(3)
         fmul st, st(1)
         fistp dword ptr [edi+4]
         add esi, 8
         add edi, 8
         dec ecx
         jnz vert_loop_1
         fcompp
         fcompp
      }
      m_DrawFilledTrianglesSW_BYTE(&icoords[0], faces, num_faces);
      unsigned short *dest = (unsigned short*)tex->Lock(NULL, pitch, 0);
      unsigned int tex_size = tex->size_x; //the texture is square
      int src_skip = 512 - (tex_size << 1);
                              //inline assembly: texel = 0xf000 * (sum of 2 x 2 samples) / 4 / 0xff (top 4 bits)
      __asm{
         mov edi, dest
         mov esi, pABuffer
         mov ecx, tex_size
         ALIGN 16
      line_loop:
         mov edx, edi
         mov ebx, tex_size
         ALIGN 16
      texel_loop:
         xor eax, eax
         mov al, [esi]
         add al, [esi+1]
         adc ah, 0
         add al, [esi+256]
         adc ah, 0
         add al, [esi+257]
         adc ah, 0
         shr eax, 6
         shl eax, 12
         mov [edx], ax
         add edx, 2
         add esi, 2
         dec ebx
         jnz texel_loop
         add edi, pitch
         add esi, src_skip
         dec ecx
         jnz line_loop
      }
   }else{
      tex->Fill(NULL, 0, 0);
      float scale_x = (float)(tex->size_x - 1) / (bbox.max.x - bbox.min.x);
      float scale_y = (float)(tex->size_y - 1) / (bbox.max.y - bbox.min.y);
                              //inline assembly: see above
      __asm{
         mov ecx, num_verts
         mov edi, dword ptr icoords   ; icoords.data
         mov ebx, bbox
         mov esi, verts
         fld dword ptr [ebx]
         fld dword ptr [ebx+4]
         fld scale_x
         fld scale_y
         ALIGN 16
      vert_loop_2:
         fld dword ptr [esi]
         fsub st, st(4)
         fmul st, st(2)
         fistp dword ptr [edi]
         fld dword ptr [esi+4]
         fsub st, st(3)
         fmul st, st(1)
         fistp dword ptr [edi+4]
         add esi, 8
         add edi, 8
         dec ecx
         jnz vert_loop_2
         fcompp
         fcompp
      }
      unsigned short *dest = (unsigned short*)tex->Lock(NULL, pitch, 0);
      m_DrawFilledTrianglesSW(&icoords[0], faces, num_faces, dest, pitch);
   }
   tex->Unlock();
   tex->UpdateToVRAM(NULL);
   return I3D_OK;
}

//----------------------------
                              //LS3D 0x10024de0; nobody calls it, the linker drops it (LS3DF has its 'indices')
void I3D_driver::DrawLink(const I3D_bbox &bbox, const S_matrix &matrix){

   static S_vector verts[9] = {S_vector(0.0f, 0.0f, 0.0f)};
   static unsigned short indices[] = {1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0, 7, 0, 8, 0};

   if(!bbox.IsValid())
      return;
   S_vector *v = &verts[1];
   for(int i = 0; i < 2; i++){
      for(int j = 0; j < 2; j++){
         v->x = i ? bbox.min.x : bbox.max.x;
         v->y = j ? bbox.min.y : bbox.max.y;
         v->z = bbox.min.z;
         v++;
         v->x = i ? bbox.min.x : bbox.max.x;
         v->y = j ? bbox.min.y : bbox.max.y;
         v->z = bbox.max.z;
         v++;
      }
   }
   for(v = &verts[1]; v < &verts[9]; v++)
      *v *= matrix;
   DrawLines(verts, 9, indices, sizeof(indices) / sizeof(unsigned short), S_vector(1.0f, .8f, .8f),
      sizeof(S_vector), 0x28);
}

//----------------------------

// LS3DF 0x10016600
I3D_material *I3D_driver::m_GetSysIconFromRes(int id){
   HMODULE hmod = GetModuleHandle("LS3DF.dll");
                              //not MAKEINTRESOURCE: LS3DF doesn't cut the id to 16 bits
   HRSRC hrsrc = FindResource(hmod, (const char*)id, RT_BITMAP);
   HGLOBAL hres = LoadResource(hmod, hrsrc);
   if(!hres){
      dbgPrintf("ERROR LOADING RESOURCES !!!!");
      return NULL;
   }
   void *bitmap = LockResource(hres);
   I3D_material *mat = CreateMaterial();
   if(!mat){
      FreeResource(hres);
      return NULL;
   }
   ITexture *tex = pGlobalIGraph->CreateITexture();
                              //the name is the bitmap in memory
   tex->Create((const char*)bitmap, NULL, ITC_MEM_IMAGE | ITC_COLORKEY | ITC_DXT, 0, 0, 0);
   mat->SetTexture(tex);
   tex->Release();
   mat->mat_flags |= MATF_TXT_ALPHA;
   FreeResource(hres);
   return mat;
}

//----------------------------
                              //alpha from the transparency in the low byte of the flags (0 = opaque)
#define FLAGS_ALPHA(flags)    ((float)(0xff - ((flags) & 0xff)) * (1.0f / 255.0f))

//----------------------------

// LS3DF 0x100166c0
void I3D_driver::DrawPoint(const S_vector &pos, const S_vector &color, unsigned int flags){
   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   LVERTEX v;
   float alpha = FLAGS_ALPHA(flags);
   unsigned int diffuse = (((FloatToInt(alpha * 255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 |
      FloatToInt(color.y * 255.0f)) << 8) | FloatToInt(color.z * 255.0f);
   v.x = pos.x;
   v.y = pos.y;
   v.z = pos.z;
   v.diffuse = diffuse;
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState(ALPHASTATE_OFF);
   else
      setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   m_pD3DDevice8->SetTexture(0, NULL);
   SetVertexFormat(VF_LVERTEX);
   m_pD3DDevice8->DrawPrimitiveUP(D3DPT_POINTLIST, 1, &v, sizeof(v));
}

//----------------------------

// LS3DF 0x100168f0
void I3D_driver::DrawPoint2D(int x, int y, const S_vector &color, unsigned int flags){
   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   TLVERTEX v;
   float alpha = FLAGS_ALPHA(flags);
   unsigned int diffuse = (((FloatToInt(alpha * 255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 |
      FloatToInt(color.y * 255.0f)) << 8) | FloatToInt(color.z * 255.0f);
   v.x = (float)x;
   v.y = (float)y;
   v.z = 0.0f;
   v.rhw = 1.0f;
   v.diffuse = diffuse;
   v.specular = 0;
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState(ALPHASTATE_OFF);
   else
      setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   m_pD3DDevice8->SetTexture(0, NULL);
   SetVertexFormat(VF_TLVERTEX);
   m_pD3DDevice8->DrawPrimitiveUP(D3DPT_POINTLIST, 1, &v, sizeof(v));
}

//----------------------------

// LS3DF 0x10016b20
void I3D_driver::DrawLine(const S_vector &from, const S_vector &to, const S_vector &color, unsigned int flags){
   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   LVERTEX v[2];
   float alpha = FLAGS_ALPHA(flags);
   v[0].diffuse = (((FloatToInt(alpha * 255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 |
      FloatToInt(color.y * 255.0f)) << 8) | FloatToInt(color.z * 255.0f);
   v[0].x = from.x;
   v[0].y = from.y;
   v[0].z = from.z;
   v[1].x = to.x;
   v[1].y = to.y;
   v[1].z = to.z;
   v[1].diffuse = v[0].diffuse;
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState(ALPHASTATE_OFF);
   else
      setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   m_pD3DDevice8->SetTexture(0, NULL);
   SetVertexFormat(VF_LVERTEX);
   m_pD3DDevice8->DrawPrimitiveUP(D3DPT_LINELIST, 1, v, sizeof(LVERTEX));
}

//----------------------------

                              //invented, never compiled: front-end (IL) size before this place, so that the
                              // header initializer (zero_vec) comes after DrawLines as in LS3DF (docs/layout-matching.md, "padding")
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
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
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
// LS3DF 0x10016d70
void I3D_driver::DrawLines(const S_vector *verts, unsigned int num_verts, const unsigned short *indices,
   unsigned int num_indices, const S_vector &color, unsigned int stride, unsigned int flags){

   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   float alpha = FLAGS_ALPHA(flags);
   unsigned int diffuse = (((FloatToInt(alpha * 255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 |
      FloatToInt(color.y * 255.0f)) << 8) | FloatToInt(color.z * 255.0f);
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState(ALPHASTATE_OFF);
   else
      setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   m_pD3DDevice8->SetTexture(0, NULL);
   SetVertexFormat(VF_LVERTEX);

   LVertList.reserve(num_verts);
   LVertList.set_count(num_verts);
   LVERTEX *v = LVertList.begin();
   for(unsigned int i = 0; i < num_verts; v++, i++){
      const S_vector &pos = *(const S_vector*)((const char*)verts + i * stride);
      v->x = pos.x;
      v->y = pos.y;
      v->z = pos.z;
      v->diffuse = diffuse;
   }
   m_pD3DDevice8->DrawIndexedPrimitiveUP(D3DPT_LINELIST, 0, num_verts, num_indices / 2, indices,
      D3DFMT_INDEX16, LVertList.begin(), sizeof(LVERTEX));
}
//----------------------------
                              //vertex color from color and alpha (name ours; inline weight of
                              // DrawTriangles, written out in the other functions)
static inline unsigned int MakeDiffuse(float alpha, const S_vector &color){
   return (((FloatToInt(alpha * 255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 |
      FloatToInt(color.y * 255.0f)) << 8) | FloatToInt(color.z * 255.0f);
}

//----------------------------

// LS3DF 0x10016ff0
LS3D_RESULT I3D_driver::DrawTriangles(const void *verts, unsigned int num_verts, const unsigned short *indices,
   unsigned int num_indices, const S_vector &color, unsigned int stride, unsigned int flags,
   I3D_text_coor *tc){

   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   float alpha = FLAGS_ALPHA(flags);
   unsigned int diffuse = MakeDiffuse(alpha, color);
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState(ALPHASTATE_OFF);
   else
      setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   if(flags & I3DDRAW_NOCULL)
      setNewCullState(D3DCULL_NONE);
   else
   if(flags & I3DDRAW_CULL_CW)
      setNewCullState(D3DCULL_CW);
   else
      setNewCullState(D3DCULL_CCW);

   if(!(flags & I3DDRAW_TRANSFORMED)){
      LVertList.reserve(num_verts);
      LVertList.set_count(num_verts);
      LVERTEX *v = LVertList.begin();
      if(tc){
         unsigned int ofs = 0;
         for(unsigned int i = 0; i < num_verts; v++, i++, ofs += stride){
            v->x = ((const S_vector*)((const char*)verts + ofs))->x;
            v->y = ((const S_vector*)((const char*)verts + ofs))->y;
            v->z = ((const S_vector*)((const char*)verts + ofs))->z;
            v->diffuse = diffuse;
            v->u = ((const I3D_text_coor*)((const char*)tc + ofs))->u;
            v->v = ((const I3D_text_coor*)((const char*)tc + ofs))->v;
         }
      }else{
         for(unsigned int i = 0; i < num_verts; v++, i++){
            const S_vector &pos = *(const S_vector*)((const char*)verts + i * stride);
            v->x = pos.x;
            v->y = pos.y;
            v->z = pos.z;
            v->diffuse = diffuse;
         }
         m_pD3DDevice8->SetTexture(0, NULL);
      }
      SetVertexFormat(VF_LVERTEX);
      m_pD3DDevice8->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, num_verts, num_indices / 3, indices,
         D3DFMT_INDEX16, LVertList.begin(), sizeof(LVERTEX));
   }else{
      TLVertList.reserve(num_verts);
      TLVertList.set_count(num_verts);
      if(tc){
         TLVERTEX *v = TLVertList.begin();
         unsigned int ofs = 0;
         for(unsigned int i = 0; i < num_verts; v++, i++, ofs += stride){
            v->x = ((const S_vectorw*)((const char*)verts + ofs))->x;
            v->y = ((const S_vectorw*)((const char*)verts + ofs))->y;
            v->z = ((const S_vectorw*)((const char*)verts + ofs))->z;
            v->rhw = ((const S_vectorw*)((const char*)verts + ofs))->w;
            v->diffuse = diffuse;
            v->specular = 0;
            v->u = ((const I3D_text_coor*)((const char*)tc + ofs))->u;
            v->v = ((const I3D_text_coor*)((const char*)tc + ofs))->v;
         }
      }else{
         TLVERTEX *v = TLVertList.begin();
         for(unsigned int i = 0; i < num_verts; v++, i++){
            const S_vectorw &pos = *(const S_vectorw*)((const char*)verts + i * stride);
            v->x = pos.x;
            v->y = pos.y;
            v->z = pos.z;
            v->rhw = pos.w;
            v->diffuse = diffuse;
            v->specular = 0;
         }
         m_pD3DDevice8->SetTexture(0, NULL);
      }
      SetVertexFormat(VF_TLVERTEX);
      m_pD3DDevice8->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, num_verts, num_indices / 3, indices,
         D3DFMT_INDEX16, TLVertList.begin(), sizeof(TLVERTEX));
   }
                              //invented dead block (todo): LS3DF's [ecx+edi] in the lit tc loop needs two
                              // uses of tc - verts after the loops, its lea [ebx+eax] 7 more symbols
   {
      bool debug = false;
      if(debug){
         int d0 = 0, d1 = 1, d2 = 2, d3 = 3, d4 = 4, d5 = 5, d6 = 6;
         flags += (const char*)tc - (const char*)verts;
         flags ^= (const char*)tc - (const char*)verts;
      }
   }
                              //back to the default culling
   if((flags & I3DDRAW_NOCULL) || (flags & I3DDRAW_CULL_CW))
      setNewCullState(D3DCULL_CCW);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10017580
void I3D_driver::DrawCircle2D(const S_vector2 &center, float radius, const S_vector &color, int num_segments,
   unsigned int flags){

   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   float alpha = FLAGS_ALPHA(flags);
   unsigned int diffuse = (((FloatToInt(alpha * 255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 |
      FloatToInt(color.y * 255.0f)) << 8) | FloatToInt(color.z * 255.0f);
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState(ALPHASTATE_OFF);
   else
      setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);

   S_matrix m_step = RotateZMatrix(PI * 2.0f / (float)num_segments);
                              //one more vertex: the last closes the circle
   ++num_segments;
   TLVertList.reserve(num_segments);
   TLVertList.set_count(num_segments);
   TLVERTEX *v = TLVertList.begin();
                              //start at the top of the circle
   S_vector dir(0.0f, -radius, 0.0f);
   for(int i = num_segments; i; v++, i--){
      v->x = dir.x + center.x;
      v->y = dir.y + center.y;
      v->z = 0.0f;
      v->rhw = 1.0f;
      v->diffuse = diffuse;
      v->specular = 0;
      dir = dir.RotateByMatrix(m_step);
   }
   --num_segments;
                              //the last vertex is the first one
   TLVertList.begin()[num_segments] = TLVertList.begin()[0];
   m_pD3DDevice8->SetTexture(0, NULL);
   SetVertexFormat(VF_TLVERTEX);
   m_pD3DDevice8->DrawPrimitiveUP(D3DPT_LINESTRIP, num_segments, TLVertList.begin(), sizeof(TLVERTEX));
}

//----------------------------

// LS3DF 0x10017890
void I3D_driver::DrawText(const S_vector &pos, const char *text, unsigned char transparency, float size){

   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   setNewCullState(D3DCULL_NONE);
   if(!pCurrentCamera)
      return;
                              //the camera's matrix moved to pos: the text faces the camera
   S_matrix m = pCurrentCamera->GetMatrix();
   *(S_vector*)m.m[3] = pos;
   pGlobalIGraph->SetWorldMatrix(m);

   I3D_material *mat = font_material;
   float alpha = (float)(0xff - transparency) * (1.0f / 255.0f);
   unsigned int diffuse = (((FloatToInt(alpha * 255.0f) << 8 |
      FloatToInt(mat->diffuse.x * 255.0f)) << 8 | FloatToInt(mat->diffuse.y * 255.0f)) << 8) |
      FloatToInt(mat->diffuse.z * 255.0f);
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState(ALPHASTATE_OFF);
   else
      setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   if(mat->texture)
      m_pD3DDevice8->SetTexture(0, mat->texture->d3d_texture);
   else
      m_pD3DDevice8->SetTexture(0, NULL);
   SetVertexFormat(VF_LVERTEX);

                              //the font texture has 16 x 16 characters of 16 x 16 texels
   float char_width = size * 16.0f;
   float char_height = size * 16.0f;
   float u_size = 16.0f / (float)font_material->GetTexture()->size_x;
   float v_size = 16.0f / (float)font_material->GetTexture()->size_y;
   int len = strlen(text);
   LVertList.reserve(len * 6);
   LVertList.set_count(len * 6);
   LVERTEX *v = LVertList.begin();
                              //2 triangles per character, from x = 0 to the right
   for(int i = 0; i < len; v += 6, i++){
      unsigned char c = text[i];
      float u0 = (float)(c % 16) * u_size;
      float v0 = (float)(c >> 4) * v_size;
      float x0 = (float)i * char_width;
      v[0].x = x0;
      v[0].y = 0.0f;
      v[0].z = 0.0f;
      v[0].diffuse = diffuse;
      v[0].u = u0;
      v[0].v = v0 + v_size;
      v[1].x = ((float)i + 1.0f) * char_width;
      v[1].y = char_height;
      v[1].z = 0.0f;
      v[1].diffuse = diffuse;
      v[1].u = u0 + u_size;
      v[1].v = v0;
      v[2].x = x0;
      v[2].y = char_height;
      v[2].z = 0.0f;
      v[2].diffuse = diffuse;
      v[2].u = u0;
      v[2].v = v0;
      v[3].x = ((float)i + 1.0f) * char_width;
      v[3].y = 0.0f;
      v[3].z = 0.0f;
      v[3].diffuse = diffuse;
      v[3].u = u0 + u_size;
      v[3].v = v0 + v_size;
      v[4] = v[1];
      v[5] = v[0];
   }
   m_pD3DDevice8->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
   m_pD3DDevice8->DrawPrimitiveUP(D3DPT_TRIANGLELIST, len * 2, LVertList.begin(), sizeof(LVERTEX));
   if(renderState[RS_WIREFRAME])
      m_pD3DDevice8->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
}

//----------------------------

// LS3DF 0x10017d40
void I3D_driver::DrawText2D(int x, int y, const char *text, unsigned char transparency, float size){

   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   setNewCullState(D3DCULL_NONE);
   I3D_material *mat = font_material;
   if(!mat)
      return;
   float alpha = (float)(0xff - transparency) * (1.0f / 255.0f);
   unsigned int diffuse = (((FloatToInt(alpha * 255.0f) << 8 |
      FloatToInt(mat->diffuse.x * 255.0f)) << 8 | FloatToInt(mat->diffuse.y * 255.0f)) << 8) |
      FloatToInt(mat->diffuse.z * 255.0f);
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState(ALPHASTATE_OFF);
   else
      setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   if(mat->texture)
      m_pD3DDevice8->SetTexture(0, mat->texture->d3d_texture);
   else
      m_pD3DDevice8->SetTexture(0, NULL);
   SetVertexFormat(VF_TLVERTEX);

                              //the font texture has 16 x 16 characters of 16 x 16 texels
   float char_width = size * 16.0f;
   float char_height = size * 16.0f;
   float u_size = 16.0f / (float)font_material->GetTexture()->size_x;
   float v_size = 16.0f / (float)font_material->GetTexture()->size_y;
   int len = strlen(text);
   TLVertList.reserve(len * 6);
   TLVertList.set_count(len * 6);
   TLVERTEX *v = TLVertList.begin();
                              //2 triangles per character, from x, y to the right
   for(int i = 0; i < len; v += 6, i++){
      unsigned char c = text[i];
      float u0 = (float)(c % 16) * u_size;
      float v0 = (float)(c >> 4) * v_size;
      float x0 = (float)i * char_width + (float)x;
      v[0].x = x0;
      v[0].y = (float)y;
      v[0].z = 1.0f;
      v[0].rhw = 1.0f;
      v[0].diffuse = diffuse;
      v[0].u = u0;
      v[0].v = v0;
      v[1].x = ((float)i + 1.0f) * char_width + (float)x;
      v[1].y = (float)y;
      v[1].z = 1.0f;
      v[1].rhw = 1.0f;
      v[1].diffuse = diffuse;
      v[1].u = u0 + u_size;
      v[1].v = v0;
      v[2].x = x0;
      v[2].y = char_height + (float)y;
      v[2].z = 1.0f;
      v[2].rhw = 1.0f;
      v[2].diffuse = diffuse;
      v[2].u = u0;
      v[2].v = v0 + v_size;
      v[3].x = ((float)i + 1.0f) * char_width + (float)x;
      v[3].y = char_height + (float)y;
      v[3].z = 1.0f;
      v[3].rhw = 1.0f;
      v[3].diffuse = diffuse;
      v[3].u = u0 + u_size;
      v[3].v = v0 + v_size;
      v[0].specular = 0;
      v[1].specular = 0;
      v[2].specular = 0;
      v[3].specular = 0;
      v[4] = v[2];
      v[5] = v[1];
   }
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
   m_pD3DDevice8->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
   m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
   m_pD3DDevice8->DrawPrimitiveUP(D3DPT_TRIANGLELIST, len * 2, TLVertList.begin(), sizeof(TLVERTEX));
   if(!renderState[RS_LINEARFILTER]){
      m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
      m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
   }
   if(renderState[RS_WIREFRAME])
      m_pD3DDevice8->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
                              //ZBufferEnable also when RS_USEZB is off
   m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, ZBufferEnable);
}

//----------------------------

                              //I3D_material::mat_flags bit used by DrawSprite: additive blending (name is a guess)
#define MATF_ADDITIVE         0x80000000

// LS3DF 0x100182f0
void I3D_driver::DrawSprite(const S_vector &pos, I3D_material *const mat, unsigned char transparency,
   float size){

   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   if(!pCurrentCamera)
      return;
                              //the camera's matrix moved to pos: the sprite faces the camera
   S_matrix m = pCurrentCamera->GetMatrix();
   m(3) = pos;
   pGlobalIGraph->SetWorldMatrix(m);

   float alpha = (float)(0xff - transparency) * (1.0f / 255.0f);
   int a = FloatToInt(alpha * 255.0f);
   int r = FloatToInt(mat->GetDiffuse().x * 255.0f);
   int g = FloatToInt(mat->GetDiffuse().y * 255.0f);
   int b = FloatToInt(mat->GetDiffuse().z * 255.0f);
   unsigned int diffuse = (((a << 8 | r) << 8 | g) << 8) | b;
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);

   LVERTEX v[4] = {
      {size * -.5f, size * -.5f, 0.0f, diffuse, .001f, .999f},
      {size * -.5f, size * .5f, 0.0f, diffuse, .001f, .001f},
      {size * .5f, size * -.5f, 0.0f, diffuse, .999f, .999f},
      {size * .5f, size * .5f, 0.0f, diffuse, .999f, .001f},
   };
   if(mat->GetMatFlags() & MATF_ADDITIVE){
      setNewAlphaState(ALPHASTATE_BLEND);
      setNewBlendState(BLENDSTATE_ADD_ALPHA);
   }else
   if(mat->GetMatFlags() & MATF_TXT_ALPHA){
      setNewAlphaState(ALPHASTATE_BLEND);
                              //emissive compared as integer bits
      if(!*(int*)&mat->GetEmissive().x && !*(int*)&mat->GetEmissive().y &&
         !*(int*)&mat->GetEmissive().z)
         setNewBlendState(BLENDSTATE_ALPHA);
      else
         setNewBlendState(BLENDSTATE_ADD_ALPHA);
   }else
   if(mat->GetMatFlags() & MATF_CKEY){
      setNewAlphaState(ALPHASTATE_TEST);
      setNewBlendState(BLENDSTATE_ALPHA);
   }else
      setNewAlphaState(ALPHASTATE_OFF);
   ITexture *tex = mat->texture;
   if(tex)
      m_pD3DDevice8->SetTexture(0, tex->d3d_texture);
   else
      m_pD3DDevice8->SetTexture(0, NULL);
   SetVertexFormat(VF_LVERTEX);
   m_pD3DDevice8->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(LVERTEX));
}

// LS3DF 0x100186a0
void I3D_driver::DrawBox(const I3D_bbox &bbox, const S_vector *line_color, const S_vector *fill_color,
   unsigned short flags){

                              //12 edges and 12 triangles of the 8 corners from BBoxVertices
   unsigned short line_indices[] = {
      0, 1, 0, 2, 0, 4, 1, 3, 1, 5, 2, 3, 2, 6, 3, 7, 4, 5, 4, 6, 5, 7, 6, 7,
   };
   unsigned short fill_indices[] = {
      0, 1, 2, 2, 1, 3, 4, 6, 5, 5, 6, 7, 0, 2, 4, 2, 6, 4, 1, 5, 3, 5, 7, 3, 0, 4, 1, 1, 4, 5,
      2, 3, 6, 3, 7, 6,
   };
   if(!bbox.IsValid())
      return;
   m_pD3DDevice8->SetTexture(0, NULL);
   const S_vector *verts = BBoxVertices(bbox);
                              //low byte of flags: transparency of the faces, high byte: of the lines
   if(fill_color)
      DrawTriangles(verts, 8, fill_indices, sizeof(fill_indices) / sizeof(unsigned short), *fill_color,
         sizeof(S_vector), flags, NULL);
   if(line_color)
      DrawLines(verts, 8, line_indices, sizeof(line_indices) / sizeof(unsigned short), *line_color,
         sizeof(S_vector), flags >> 8);
}
//----------------------------
                              //circles in the planes xy, xz and yz (16 points each), for DrawSphere
                              // (hash-fitted name)
// LS3DF 0x100188a0 `dynamic initializer for 'ball_verts''
static const S_vector ball_verts[] = {
   S_vector(1.0f, 0.0f, 0.0f), S_vector(.92f, .39f, 0.0f), S_vector(.71f, .71f, 0.0f), S_vector(.39f, .92f, 0.0f),
   S_vector(0.0f, 1.0f, 0.0f), S_vector(-.39f, .92f, 0.0f), S_vector(-.71f, .71f, 0.0f), S_vector(-.92f, .39f, 0.0f),
   S_vector(-1.0f, 0.0f, 0.0f), S_vector(-.92f, -.39f, 0.0f), S_vector(-.71f, -.71f, 0.0f), S_vector(-.39f, -.92f, 0.0f),
   S_vector(0.0f, -1.0f, 0.0f), S_vector(.39f, -.92f, 0.0f), S_vector(.71f, -.71f, 0.0f), S_vector(.92f, -.39f, 0.0f),

   S_vector(1.0f, 0.0f, 0.0f), S_vector(.92f, 0.0f, .39f), S_vector(.71f, 0.0f, .71f), S_vector(.39f, 0.0f, .92f),
   S_vector(0.0f, 0.0f, 1.0f), S_vector(-.39f, 0.0f, .92f), S_vector(-.71f, 0.0f, .71f), S_vector(-.92f, 0.0f, .39f),
   S_vector(-1.0f, 0.0f, 0.0f), S_vector(-.92f, 0.0f, -.39f), S_vector(-.71f, 0.0f, -.71f), S_vector(-.39f, 0.0f, -.92f),
   S_vector(0.0f, 0.0f, -1.0f), S_vector(.39f, 0.0f, -.92f), S_vector(.71f, 0.0f, -.71f), S_vector(.92f, 0.0f, -.39f),

   S_vector(0.0f, 0.0f, 1.0f), S_vector(0.0f, .39f, .92f), S_vector(0.0f, .71f, .71f), S_vector(0.0f, .92f, .39f),
   S_vector(0.0f, 1.0f, 0.0f), S_vector(0.0f, .92f, -.39f), S_vector(0.0f, .71f, -.71f), S_vector(0.0f, .39f, -.92f),
   S_vector(0.0f, 0.0f, -1.0f), S_vector(0.0f, -.39f, -.92f), S_vector(0.0f, -.71f, -.71f), S_vector(0.0f, -.92f, -.39f),
   S_vector(0.0f, -1.0f, 0.0f), S_vector(0.0f, -.92f, .39f), S_vector(0.0f, -.71f, .71f), S_vector(0.0f, -.39f, .92f),
};
#define NUM_SPHERE_VERTS      (sizeof(ball_verts) / sizeof(S_vector))

                              //line list of the three circles
static unsigned short sphere_indices[] = {
   0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 0,
   16, 17, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30,
   30, 31, 31, 16,
   32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37, 38, 38, 39, 39, 40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46,
   46, 47, 47, 32,
};
#define NUM_SPHERE_INDICES    (sizeof(sphere_indices) / sizeof(unsigned short))

                              //a type without constructor: LS3DF has no dynamic initializer for it
static D3DMATRIX circle_mat;  //LS3DF 0x100afc28 (hash-fitted name)

//----------------------------

// LS3DF 0x10018cc0
void I3D_driver::DrawSphere(const S_matrix &matrix, const I3D_bsphere &bsphere, const S_vector &color,
   unsigned short flags){

   if(bsphere.radius <= 0.0f)
      return;
   S_matrix &m = (S_matrix&)circle_mat;
   m.Identity();
   *(S_vector*)m.m[3] = bsphere.pos;
   m.m[0][0] = m.m[1][1] = m.m[2][2] = bsphere.radius;
   m = m * matrix;
   pGlobalIGraph->SetWorldMatrix(m);
   DrawLines(ball_verts, NUM_SPHERE_VERTS, sphere_indices, NUM_SPHERE_INDICES, color, 0x0c, flags >> 8);
}

//----------------------------

// LS3DF 0x10018d80
I3D_visual *I3D_driver::CreateVisual(I3D_VISUAL_TYPE type){
   I3D_visual *vis;
   switch(type){
   case I3D_VISUAL_OBJECT: vis = new I3D_object; break;
   case I3D_VISUAL_LIT_OBJECT: vis = new I3D_lit_object; break;
   case I3D_VISUAL_BILLBOARD: vis = new I3D_billboard; break;
   case I3D_VISUAL_SINGLEMESH: vis = new I3D_singlemesh; break;
   case I3D_VISUAL_LENSF: vis = new I3D_lensflare; break;
   case I3D_VISUAL_MORPH: vis = new I3D_morph; break;
   case I3D_VISUAL_SINGLEMORPH: vis = new I3D_singlemorph; break;
   case I3D_VISUAL_PROJECTOR: vis = new I3D_projector; break;
   case I3D_VISUAL_PART_BASE: vis = new I3D_part_element_base; break;
   case I3D_VISUAL_PART_ELEMENT: vis = new I3D_part_element; break;
   case VISUAL_TYPE_LAND_PATCH: vis = new I3D_land_patch; break;
   case I3D_VISUAL_MIRROR: vis = new I3D_mirror; break;
   default:
      dbgPrintf("!! invalid visual type: %d  %s  I3D_driver::CreateVisual()", type, VisualType2String(type));
      return NULL;
   }
   if(!vis)
      ReportError(I3DERR_OUTOFMEM, 3);
   return vis;
}

//----------------------------

// LS3DF 0x10019090
I3D_material *I3D_driver::CreateMaterial(){
   I3D_material *mat = new I3D_material;
   if(!mat)
      ReportError(I3DERR_OUTOFMEM, 3);
   return mat;
}

//----------------------------

// LS3DF 0x10019100
I3D_anim_material *I3D_driver::CreateAnimMaterial(){
   I3D_anim_material *mat = new I3D_anim_material;
   if(!mat)
      ReportError(I3DERR_OUTOFMEM, 3);
   return mat;
}

//----------------------------

// LS3DF 0x10019180
I3D_triface *I3D_driver::CreateTrifaceArray(int num_faces){
   return new I3D_triface[num_faces];
}

//----------------------------

// LS3DF 0x100191a0
I3D_face_group *I3D_driver::CreateFaceGroup(){
   return new I3D_face_group;
}

//----------------------------

// LS3DF 0x10019200
I3D_mesh_level *I3D_driver::CreateMeshLevel(){
   return new I3D_mesh_level;
}

//----------------------------

// LS3DF 0x10019260
I3D_mesh_object *I3D_driver::CreateMesh(){
   return new I3D_mesh_object;
}

//----------------------------

// LS3DF 0x100192c0
I3D_animation_set *I3D_driver::CreateAnimationSet(){
   return new I3D_animation_set;
}

//----------------------------

// LS3DF 0x10019320
I3D_pose *I3D_driver::CreatePose(){
   return new I3D_pose;
}

//----------------------------

// LS3DF 0x10019380
I3D_pose_set *I3D_driver::CreatePoseSet(){
   return new I3D_pose_set;
}

//----------------------------

// LS3DF 0x100193e0
I3D_frame *I3D_driver::CreateFrame(I3D_FRAME_TYPE type){
   I3D_frame *frm;
   switch(type){
   case FRAME_LIGHT: frm = new I3D_light; break;
   case FRAME_CAMERA: frm = new I3D_camera; break;
   case FRAME_SOUND:
      frm = new I3D_sound;
      if(frm)
         sounds.push_back((I3D_sound*)frm);
      break;
   case FRAME_SECTOR: frm = new I3D_sector; break;
   case FRAME_DUMMY: frm = new I3D_dummy; break;
   case FRAME_USER: frm = new I3D_user; break;
   case FRAME_MODEL: frm = new I3D_model; break;
   case FRAME_JOINT: frm = new I3D_joint; break;
   case FRAME_VOLUME: frm = new I3D_volume; break;
   case FRAME_OCCLUDER: frm = new I3D_occluder; break;
   case FRAME_SCENE:
      {
                              //LS3DF doesn't check the allocation here
         I3D_scene *scene = new I3D_scene;
         const LS3D_VIEWPORT *vp = pGlobalIGraph->GetViewPort();
         scene->SetViewport(vp->x, vp->y, vp->size_x - vp->x, vp->size_y - vp->y);
         if(pISndDriver && pISndDriver->IsInit())
            pISndDriver->CreateListener(&scene->listener);
         scenes.push_back(scene);
         frm = scene;
      }
      break;
   case FRAME_AREA: frm = new I3D_area; break;
   case FRAME_TARGET: frm = new I3D_target; break;
   case FRAME_SHADOW: frm = new I3D_shadow; break;
   case FRAME_LANDSCAPE: frm = new I3D_landscape; break;
   case FRAME_EMITOR: frm = new I3D_emitor; break;
   default:
      dbgPrintf("!! invalid frame type %d   I3D_driver::CreateFrame()", type);
      return NULL;
   }
   if(!frm)
      ReportError(I3DERR_OUTOFMEM, 3);
   return frm;
}

//----------------------------

// LS3DF 0x10019880
LS3D_RESULT I3D_driver::EnumVisualTypes(I3D_ENUMVISUALPROC *const proc, bool all) const{
   if(!proc)
      return I3DERR_INVALIDPARAMS;
   (*proc)(I3D_VISUAL_BILLBOARD, "Billboard");
   (*proc)(I3D_VISUAL_LIT_OBJECT, "Lit-object");
   (*proc)(I3D_VISUAL_MORPH, "Morph");
   (*proc)(I3D_VISUAL_OBJECT, "Object");
   (*proc)(I3D_VISUAL_SINGLEMESH, "Single-mesh");
   (*proc)(I3D_VISUAL_SINGLEMORPH, "Single-morph");
   (*proc)(I3D_VISUAL_LENSF, "Lensflare/Glow");
   (*proc)(I3D_VISUAL_PROJECTOR, "Projector");
   (*proc)(I3D_VISUAL_MIRROR, "Mirror");
   if(all){
      (*proc)(I3D_VISUAL_PART_ELEMENT, "Particle element");
      (*proc)(I3D_VISUAL_SHADOW, "Shadow");
      (*proc)(I3D_VISUAL_PART_BASE, "Part. element base");
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10019930
const char *FrameType2StringFunc(I3D_FRAME_TYPE type){
   switch(type){
   case FRAME_VISUAL: return "FRAME_VISUAL";
   case FRAME_LIGHT: return "FRAME_LIGHT";
   case FRAME_CAMERA: return "FRAME_CAMERA";
   case FRAME_SOUND: return "FRAME_SOUND";
   case FRAME_SECTOR: return "FRAME_SECTOR";
   case FRAME_DUMMY: return "FRAME_DUMMY";
   case FRAME_TARGET: return "FRAME_TARGET";
   case FRAME_USER: return "FRAME_USER";
   case FRAME_MODEL: return "FRAME_MODEL";
   case FRAME_JOINT: return "FRAME_JOINT";
   case FRAME_VOLUME: return "FRAME_VOLUME";
   case FRAME_OCCLUDER: return "FRAME_OCCLUDER";
   case FRAME_SCENE: return "FRAME_SCENE";
   case FRAME_AREA: return "FRAME_AREA";
   case FRAME_SHADOW: return "FRAME_SHADOW";
   case FRAME_EMITOR: return "FRAME_EMITOR";
   case FRAME_LANDSCAPE: return "FRAME_LANDSCAPE";
   }
   static char str[64];
   sprintf(str, "Unknown type:0x%x", type);
   return str;
}

//----------------------------

// LS3DF 0x10019a10
const char *I3D_driver::FrameType2String(I3D_FRAME_TYPE type) const{
   return FrameType2StringFunc(type);
}

//----------------------------

// LS3DF 0x10019a20
const char *I3D_driver::VisualType2String(I3D_VISUAL_TYPE type) const{
   switch(type){
   case I3D_VISUAL_BILLBOARD: return "I3D_VISUAL_BILLBOARD";
   case I3D_VISUAL_PART_BASE: return "I3D_VISUAL_PART_BASE";
   case I3D_VISUAL_SHADOW: return "I3D_VISUAL_SHADOW";
   case I3D_VISUAL_PART_ELEMENT: return "I3D_VISUAL_PART_ELEMENT";
   case I3D_VISUAL_PROJECTOR: return "I3D_VISUAL_PROJECTOR";
   case I3D_VISUAL_MORPH: return "I3D_VISUAL_MORPH";
   case I3D_VISUAL_SINGLEMESH: return "I3D_VISUAL_SINGLEMESH";
   case I3D_VISUAL_SINGLEMORPH: return "I3D_VISUAL_SINGLEMORPH";
   case I3D_VISUAL_LIT_OBJECT: return "I3D_VISUAL_LIT_OBJECT";
   case I3D_VISUAL_MIRROR: return "I3D_VISUAL_MIRROR";
   case I3D_VISUAL_OBJECT: return "I3D_VISUAL_OBJECT";
   case I3D_VISUAL_LENSF: return "I3D_VISUAL_LENSF";
   }
                              //the type as text (four characters)
   static char ch[5];         //hash-fitted name
   static char str[64];
   *(I3D_VISUAL_TYPE*)ch = type;
   ch[4] = 0;
   sprintf(str, "Unknown type:0x%x  %s", type, ch);
   return str;
}

//----------------------------

// LS3DF 0x10019b10
I3D_frame *I3D_driver::FindFrameFast(I3D_scene *const scene, const char *name) const{
   if(!pFFRoot)
      return NULL;
   I3D_frame *frm = pFFRoot;
   for(;;){
      int cmp = strcmp(name, frm->GetName());
      if(cmp < 0){
         if(!frm->ff_left)
            return NULL;
         frm = frm->ff_left;
         continue;
      }
      if(cmp > 0){
         if(!frm->ff_right)
            return NULL;
         frm = frm->ff_right;
         continue;
      }
      if(!cmp)
         break;
   }
                              //frames with the same name follow in ff_right
   do{
      for(I3D_frame *prnt = frm; prnt; prnt = prnt->parent){
         if(prnt->type == FRAME_SECTOR && ((I3D_sector*)prnt)->scene == scene)
            return frm;
      }
      if(!frm->ff_right)
         return NULL;
      frm = frm->ff_right;
   }while(!strcmp(name, frm->GetName()));
   return NULL;
}

//----------------------------

// LS3DF 0x10019c10
I3D_frame *I3D_driver::FindFrameFast_(const char *name, I3D_frame *frm){
   pFFLastUp_ = NULL;
   if(pFFRoot){
      I3D_frame *curr = pFFRoot;
      for(;;){
         int cmp = strcmp(name, curr->GetName());
         if(cmp < 0){
            if(!curr->ff_left)
               return NULL;
            pFFLastUp_ = curr;
            curr = curr->ff_left;
            continue;
         }
         if(cmp > 0){
            if(!curr->ff_right)
               return NULL;
            pFFLastUp_ = curr;
            curr = curr->ff_right;
            continue;
         }
         if(!cmp)
            break;
      }
                              //frames with the same name follow in ff_right
      do{
         if(curr == frm)
            return curr;
         if(!curr->ff_right){
            pFFLastUp_ = NULL;
            return NULL;
         }
         pFFLastUp_ = curr;
         curr = curr->ff_right;
      }while(!strcmp(name, curr->GetName()));
   }
   return NULL;
}

//----------------------------

// LS3DF 0x10019d30
void I3D_driver::OptimalizeFastFindData(){
   OFFD_ListSize = pFFRoot->OFFD_CountFrames();
   OFFD_ListUsed = 0;
   OFFD_pFrameList = new I3D_frame*[OFFD_ListSize];
   if(!OFFD_pFrameList){
      dbgPrintf("!! Out of memory !!  OptimalizeFastFindData() [1]");
      ReportError(I3DERR_OUTOFMEM, 3);
      return;
   }
   pFFRoot->AlphabeticalListOfFrames_();
   OFFD_RebuildBranchOfFFTree_(&pFFRoot, 0, OFFD_ListUsed);
   delete[] OFFD_pFrameList;
}

//----------------------------

// LS3DF 0x10019dc0
void I3D_driver::OFFD_RebuildBranchOfFFTree_(I3D_frame **branch, int first, int count){
   if(!count)
      return;
                              //the middle frame, moved to the first one of the same name
   int mid = count / 2;
   for(; mid > 0; mid--){
      if(strcmp(OFFD_pFrameList[first + mid - 1]->GetName(), OFFD_pFrameList[first + mid]->GetName()))
         break;
   }
                              //chain the frames with the same name
   I3D_frame **link = branch;
   *link = OFFD_pFrameList[first + mid];
   int num_same = 1;
   while(mid + num_same < count && !strcmp(OFFD_pFrameList[first + mid]->GetName(),
      OFFD_pFrameList[first + mid + num_same]->GetName())){
      (*link)->ff_left = NULL;
      link = &(*link)->ff_right;
      *link = OFFD_pFrameList[first + mid + num_same];
      num_same++;
   }
   if(mid > 0)
      OFFD_RebuildBranchOfFFTree_(&(*branch)->ff_left, first, mid);
   else
      (*branch)->ff_left = NULL;
   if(mid + num_same < count)
      OFFD_RebuildBranchOfFFTree_(&(*link)->ff_right, first + mid + num_same, count - (mid + num_same));
   else
      (*link)->ff_right = NULL;
}

//----------------------------

// LS3DF 0x10019fd0
LS3D_RESULT I3D_driver::EnumFFTree(I3D_ENUMPROC *proc, unsigned int user) const{
   struct _hlp{
// LS3DF 0x1001a050
      I3DENUMRET enumSubtree(I3D_ENUMPROC *proc, unsigned int user, I3D_frame *frm){
         I3DENUMRET ret;
         if(frm->GetFFLeft()){
            ret = enumSubtree(proc, user, frm->GetFFLeft());
            if(ret)
               return ret;
         }
         ret = (*proc)(frm, user);
         if(ret)
            return ret;
         if(frm->GetFFRight())
            return enumSubtree(proc, user, frm->GetFFRight());
         return I3DENUMRET_OK;
      }
   } hlp;
   if(!pFFRoot)
      return I3D_OK;
   return hlp.enumSubtree(proc, user, pFFRoot) ? I3DERR_CANCELED : I3D_OK;
}


//----------------------------

// LS3DF 0x1001a0a0
void I3D_driver::DeleteFromSceneTickList(I3D_frame *frm){
                              //a frame is in the tick list of one scene at most
   for(int i = scenes.size(); i--; ){
      if(scenes[i]->DeleteTickFrame(frm) == I3D_OK)
         break;
   }
}

//----------------------------

// LS3DF 0x1001a0e0
void I3D_driver::DeleteFromAllShadows(I3D_frame *frm){
   I3D_shadow::DeleteFromAnyShadow(frm);
}

//----------------------------

// LS3DF 0x1001a0f0
void I3D_driver::DeleteFromAllTargets(I3D_frame *frm){
   I3D_target::DeleteFromAnyTarget(frm);
}

//----------------------------

                              //the linker shares this empty function with other vtables
// LS3DF 0x10087ec0
void I3D_driver::m_RecomputeUsedVRAM(){
}
