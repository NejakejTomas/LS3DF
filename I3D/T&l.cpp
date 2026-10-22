// Vertex transform and lighting helpers (LS3DF.dll, game 1.2). The file name follows LS3D's T&l.obj.

#include "I3D\I3d_math.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_object.h"
#include "I3D\I3d_dummy.h"
#include "I3D\I3d_driver.h"
#include "I3D\render.h"

                              //constants for the __asm code of this file (in .data, not compiler constants; LS3D
                              // names)
                              //Float128: 255 when the device has no D3DTOP_MODULATE2X (IGraph::Init)
float Float128 = 128.0f;      //LS3DF 0x100a9470
float Float2 = 2.0f;          //LS3DF 0x100a9474
float Float05 = .5f;          //LS3DF 0x100a9478
float Float1 = 1.0f;          //LS3DF 0x100a947c

I3D_sector *pCurrentSector;   //LS3DF 0x101c5004, set by LightingSetSector (LS3D name)

//----------------------------

// LS3DF 0x10065a60
void LightingSetSector(I3D_sector *sct){
   pCurrentSector = sct;
}

//----------------------------
                              //mock: writes white diffuse colors with the alpha of the level of detail (the real
                              // code lights the vertices by the lights of pCurrentSector)
// LS3DF mock 0x10065a70
bool LightingProcess(void *dst, unsigned int dst_stride, I3D_mesh_level *mlevel, void *src, unsigned int src_stride,
   I3D_object *obj, const S_matrix &m, unsigned int unknown, bool changed, lod *lp){
   OutputDebugString("bool LightingProcess(void *dst, unsigned int dst_stride, I3D_mesh_level *mlevel, void *src, "
      "unsigned int src_stride, I3D_object *obj, const S_matrix &m, unsigned int unknown, bool changed, lod *lp)\n");
   unsigned int color = (lp->alpha << 24) | 0xffffff;
   for(unsigned int i = mlevel->num_vertices; i; i--, dst = (unsigned char*)dst + dst_stride)
      *(unsigned int*)dst = color;
   return true;
}

//----------------------------

// LS3DF 0x10066b50
void TransparencyProcess(void *dst, unsigned int dst_stride, I3D_mesh_level *mlevel, I3D_object *obj, lod *lp){
   if(!mlevel || !mlevel->fgroups)
      return;
   I3D_material *mat = mlevel->fgroups->material;
   unsigned char alpha;
   if(mat)
      alpha = (unsigned char)FloatToInt(obj->lod_fade * obj->transparency * mat->alpha * 255.0f);
   else
      alpha = (unsigned char)FloatToInt(obj->lod_fade * obj->transparency * 255.0f);
   lp->alpha_dirty = false;
   if(alpha == lp->alpha)
      return;
   lp->alpha = alpha;
                              //alpha byte of the diffuse colors
   unsigned char *p = (unsigned char*)dst + 3;
   for(unsigned int i = mlevel->num_vertices; i; i--, p += dst_stride)
      *p = alpha;
}

//----------------------------
                              //__asm: modes 0 and 1 are hand-written loops in LS3DF (FPU stack code, float bit
                              // tests, aligned labels); a function with __asm is not optimized by VC6, which
                              // gives the code of the other modes; the names of the locals decide their stack
                              // slots (docs/codegen.md)
// LS3DF 0x10067d20
void EnvProcess(void *dst, unsigned int dst_stride, void *src, unsigned int src_stride, unsigned int num,
   S_vector &cam_pos, const S_matrix &m, float scale, float u_offset, float v_offset, int mode, I3D_frame *frm){
   switch(mode){
   case 0:
                              //sphere mapping by the camera direction reflected on the normal (u from x, v from
                              // y; z gives the size of the sphere's circle)
      {
         S_vector n;
         float dump;          //for popping the FPU stack
         __asm{
      mov ecx, num
      mov esi, src
      mov edi, dst
      ALIGN 16
   e0_loop:
                              //dir = cam_pos - world position
      mov edx, cam_pos
      fld dword ptr [edx+8]
      fld dword ptr [edx+4]
      fld dword ptr [edx]
      mov edx, m
      fld dword ptr [esi]
      fmul dword ptr [edx]
      fadd dword ptr [edx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fsubp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [edx+4]
      fadd dword ptr [edx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fsubp st(2), st
      fld dword ptr [esi]
      fmul dword ptr [edx+8]
      fadd dword ptr [edx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fsubp st(3), st
                              //n = normal rotated by m; k = 2 * (n . dir)
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fst dword ptr n
      fmul st, st(1)
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fst dword ptr n+4
      fmul st, st(3)
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fst dword ptr n+8
      fmul st, st(4)
      faddp st(1), st
      fmul Float2
                              //r = n * k - dir
      fld dword ptr n
      fmul st, st(1)
      fsub st, st(2)
      fxch st(2)
      fstp dump
      fld dword ptr n+4
      fmul st, st(1)
      fsub st, st(3)
      fxch st(3)
      fstp dump
      fld dword ptr n+8
      fmul st, st(1)
      fsub st, st(4)
      fxch st(4)
      fcompp
                              //normalize r
      fld st(0)
      fmul st(0), st
      fld st(2)
      fmul st(0), st
      faddp st(1), st
      fld st(3)
      fmul st(0), st
      faddp st(1), st
      fsqrt
      fld Float1
      fdivr st(1), st
      fxch st(1)
      fmul st(2), st
      fmul st(3), st
      fmulp st(4), st
                              //r.z + 1 = 0: the middle of the map
      fadd st(3), st
      fxch st(3)
      fst dump
      cmp dump, 322BCC77h
      jl e0_center
                              //u, v = r.xy / (sqrt(r.z + 1) * scale) + .5 + offset
      fsqrt
      fmul scale
      fdivr st, st(3)
      fmul st(1), st
      fchs
      fmulp st(2), st
      fadd Float05
      fadd u_offset
      fstp dword ptr [edi]
      fadd Float05
      fadd v_offset
      fstp dword ptr [edi+4]
      fstp dump
      add edi, dst_stride
      add esi, src_stride
      dec ecx
      jnz e0_loop
      jmp e0_end
      ALIGN 16
   e0_center:
      fcompp
      fld Float05
      fadd u_offset
      fstp dword ptr [edi]
      fstp dump
      fld Float05
      fadd v_offset
      fstp dword ptr [edi+4]
      fstp dump
      add edi, dst_stride
      add esi, src_stride
      dec ecx
      jnz e0_loop
      ALIGN 16
   e0_end:
         }
      }
      break;
   case 1:
                              //as mode 0, but v from z and the size from y
      {
         S_vector n;
         float dump;          //for popping the FPU stack
         __asm{
      mov ecx, num
      mov esi, src
      mov edi, dst
      ALIGN 16
   e1_loop:
      mov edx, cam_pos
      fld dword ptr [edx+8]
      fld dword ptr [edx+4]
      fld dword ptr [edx]
      mov edx, m
      fld dword ptr [esi]
      fmul dword ptr [edx]
      fadd dword ptr [edx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fsubp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [edx+4]
      fadd dword ptr [edx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fsubp st(2), st
      fld dword ptr [esi]
      fmul dword ptr [edx+8]
      fadd dword ptr [edx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fsubp st(3), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fst dword ptr n
      fmul st, st(1)
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fst dword ptr n+4
      fmul st, st(3)
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fst dword ptr n+8
      fmul st, st(4)
      faddp st(1), st
      fmul Float2
      fld dword ptr n
      fmul st, st(1)
      fsub st, st(2)
      fxch st(2)
      fstp dump
      fld dword ptr n+4
      fmul st, st(1)
      fsub st, st(3)
      fxch st(3)
      fstp dump
      fld dword ptr n+8
      fmul st, st(1)
      fsub st, st(4)
      fxch st(4)
      fcompp
      fld st(0)
      fmul st(0), st
      fld st(2)
      fmul st(0), st
      faddp st(1), st
      fld st(3)
      fmul st(0), st
      faddp st(1), st
      fsqrt
      fld Float1
      fdivr st(1), st
      fxch st(1)
      fmul st(2), st
      fmul st(3), st
      fmulp st(4), st
                              //r.y + 1 = 0: the middle of the map
      fadd st(2), st
      fxch st(2)
      fst dump
      cmp dump, 322BCC77h
      jl e1_center
                              //u, v = r.xz / (sqrt(r.y + 1) * scale) + .5 + offset
      fsqrt
      fmul scale
      fdivr st, st(2)
      fmul st(1), st
      fmulp st(3), st
      fadd Float05
      fadd u_offset
      fstp dword ptr [edi]
      fstp dump
      fadd Float05
      fadd v_offset
      fstp dword ptr [edi+4]
      add edi, dst_stride
      add esi, src_stride
      dec ecx
      jnz e1_loop
      jmp e1_end
      ALIGN 16
   e1_center:
      fcompp
      fld Float05
      fadd u_offset
      fstp dword ptr [edi]
      fcompp
      fld Float05
      fadd v_offset
      fstp dword ptr [edi+4]
      add edi, dst_stride
      add esi, src_stride
      dec ecx
                              //bug of the original: continues in the loop of mode 0
      jnz e0_loop
   e1_end:
         }
      }
      break;
   case 2:
                              //planar mappings: 2 coordinates of the world position; renderState[62] is a float
                              // scale here (1.0 after I3D_driver::Init)
      {
         float size = *(float*)&renderState[RS_FREE_VRAM_VB];
         float factor = size * scale * .3535534f;
         while(num--){
            const S_vector &pos_src = *(const S_vector*)src;
            S_vector world_pos = pos_src * m;
            ((float*)dst)[0] = world_pos.x * factor;
            ((float*)dst)[1] = world_pos.z * factor;
            dst = (unsigned char*)dst + dst_stride;
            src = (unsigned char*)src + src_stride;
         }
      }
      break;
   case 3:
      {
         float size = *(float*)&renderState[RS_FREE_VRAM_VB];
         float factor = size * scale * .3535534f;
         while(num--){
            const S_vector &pos_src = *(const S_vector*)src;
            S_vector world_pos = pos_src * m;
            ((float*)dst)[0] = world_pos.y * factor;
            ((float*)dst)[1] = world_pos.z * factor;
            dst = (unsigned char*)dst + dst_stride;
            src = (unsigned char*)src + src_stride;
         }
      }
      break;
   case 4:
      {
         float size = *(float*)&renderState[RS_FREE_VRAM_VB];
         float factor = size * scale * .3535534f;
         while(num--){
            const S_vector &pos_src = *(const S_vector*)src;
            S_vector world_pos = pos_src * m;
            ((float*)dst)[0] = world_pos.x * factor;
            ((float*)dst)[1] = world_pos.y * factor;
            dst = (unsigned char*)dst + dst_stride;
            src = (unsigned char*)src + src_stride;
         }
      }
      break;
   case 5:
                              //position in the space of frm, clamped to [0, 1]
      if(!frm)
         break;
      {
         I3D_dummy *dmy = (I3D_dummy*)frm;
         S_matrix m_tex = m * dmy->GetWorldMatrixInv();
         while(num--){
            const S_vector &pos_src = *(const S_vector*)src;
            S_vector tex_pos = pos_src * m_tex;
            if(tex_pos.z < 0.0f)
               ((float*)dst)[0] = 0.0f;
            else
            if(tex_pos.z > 1.0f)
               ((float*)dst)[0] = 1.0f;
            else
               ((float*)dst)[0] = tex_pos.z;
            if(tex_pos.y < 0.0f)
               ((float*)dst)[1] = 1.0f;
            else
            if(tex_pos.y > 1.0f)
               ((float*)dst)[1] = 0.0f;
            else
               ((float*)dst)[1] = 1.0f - tex_pos.y;
            dst = (unsigned char*)dst + dst_stride;
            src = (unsigned char*)src + src_stride;
         }
      }
      break;
   }
}

//----------------------------
                              //transform num vertices of src: positions by m, normals by m_rot (rotation only)
                              //__asm: LS3DF's loop is hand-written (no C++ prologue code, aligned loop start, no
                              // test for num = 0)
// LS3DF 0x10068360
void TransformProcess(POS_NORM *dst, LS3DVERTEX *src, int num, const S_matrix &m, const S_matrix &m_rot){
   __asm{
      mov ecx, num
      mov esi, src
      mov edi, dst
      mov edx, m
      mov eax, m_rot
      ALIGN 16
   tp_loop:
      fld dword ptr [esi]
      fmul dword ptr [edx]
      fadd dword ptr [edx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fstp dword ptr [edi]
      fld dword ptr [esi]
      fmul dword ptr [edx+4]
      fadd dword ptr [edx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fstp dword ptr [edi+4]
      fld dword ptr [esi]
      fmul dword ptr [edx+8]
      fadd dword ptr [edx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fstp dword ptr [edi+8]
                              //normal
      fld dword ptr [esi+0Ch]
      fmul dword ptr [eax]
      fld dword ptr [esi+10h]
      fmul dword ptr [eax+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [eax+20h]
      faddp st(1), st
      fstp dword ptr [edi+0Ch]
      fld dword ptr [esi+0Ch]
      fmul dword ptr [eax+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [eax+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [eax+24h]
      faddp st(1), st
      fstp dword ptr [edi+10h]
      fld dword ptr [esi+0Ch]
      fmul dword ptr [eax+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [eax+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [eax+28h]
      faddp st(1), st
      fstp dword ptr [edi+14h]
      add edi, 18h
      add esi, 20h
      dec ecx
      jnz tp_loop
   }
}

//----------------------------
                              //like TransformProcess, but blends 2 transforms (skinning) by a weight per vertex:
                              // dst = (m0 * weight + m1 * (1 - weight)) applied to src; normals by m0_rot, m1_rot
                              //__asm: hand-written loop like TransformProcess
// LS3DF 0x10068430
void TransformProcessW(POS_NORM *dst, LS3DVERTEX *src, int num, const S_matrix &m0, const S_matrix &m0_rot,
   float *weights, const S_matrix &m1, const S_matrix &m1_rot){
   __asm{
      mov ecx, num
      mov esi, src
      mov edi, dst
      push ebx
      mov ebx, m0
      mov eax, weights
      ALIGN 16
   tpw_loop:
                              //position
      fld dword ptr [esi]
      fmul dword ptr [ebx]
      fadd dword ptr [ebx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [ebx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [ebx+20h]
      faddp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [ebx+4]
      fadd dword ptr [ebx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [ebx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [ebx+24h]
      faddp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [ebx+8]
      fadd dword ptr [ebx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [ebx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [ebx+28h]
      faddp st(1), st
      mov edx, m1
      fld dword ptr [esi]
      fmul dword ptr [edx]
      fadd dword ptr [edx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [edx+4]
      fadd dword ptr [edx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [edx+8]
      fadd dword ptr [edx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+28h]
      faddp st(1), st
                              //a * w + b * (1 - w)
      fld dword ptr [eax]
      fmul st(4), st
      fmul st(5), st
      fmul st(6), st
      fld Float1
      fsubrp st(1), st
      fmul st(3), st
      fmul st(2), st
      fmulp st(1), st
      faddp st(3), st
      faddp st(3), st
      faddp st(3), st
      fstp dword ptr [edi+8]
      fstp dword ptr [edi+4]
      fstp dword ptr [edi]
                              //normal
      mov edx, m0_rot
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      mov edx, m1_rot
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+28h]
      faddp st(1), st
                              //a * w + b * (1 - w)
      fld dword ptr [eax]
      fmul st(4), st
      fmul st(5), st
      fmul st(6), st
      fld Float1
      fsubrp st(1), st
      fmul st(3), st
      fmul st(2), st
      fmulp st(1), st
      faddp st(3), st
      faddp st(3), st
      faddp st(3), st
      fstp dword ptr [edi+14h]
      fstp dword ptr [edi+10h]
      fstp dword ptr [edi+0Ch]
      add eax, 4
      add edi, 18h
      add esi, 20h
      dec ecx
      jnz tpw_loop
      pop ebx
   }
}

//----------------------------
                              //fog byte of each vertex from its depth (z, or z / w for z in [0, 1)) and the
                              // light's range scaled by the camera: mode 1 = 255 far away, mode 0 = 255 near
                              //__asm: LS3DF's loops are hand-written (fld1 kept on the FPU stack, sign tests on
                              // the float bytes, fcompp, fistp, aligned loop starts); no C++ gives this code
// LS3DF 0x100685d0
void FogProcess(unsigned char *fog, float *depth, unsigned int stride, unsigned int num, I3D_light *lp, int mode){
   if(!lp)
      return;
   switch(mode){
   case 0:
      {
         float range_f = pCurrentCamera->range_f * lp->range_f_scaled;
         float range_n = range_f * lp->range_n_scaled;
         float k = 255.0f / (range_f - range_n);
         float tmp;
         __asm{
      mov ecx, num
      mov esi, depth
      mov edx, esi
      add edx, 4
      mov edi, fog
      mov ebx, stride
      fld1
      ALIGN 16
   f0_loop:
                              //d = z, or z / w for z in [0, 1)
      fld dword ptr [esi]
      test byte ptr [esi+3], 80h
      jnz f0_d
      fsub st, st(1)
      fstp tmp
      test byte ptr tmp+3, 80h
      fld dword ptr [esi]
      jz f0_d
      fdiv dword ptr [edx]
   f0_d:
                              //d >= range_f: full fog
      fld st(0)
      fsub range_f
      fstp tmp
      test byte ptr tmp+3, 80h
      fld st(0)
      jnz f0_near
      mov byte ptr [edi], 0
      fcompp
      jmp f0_next
   f0_near:
                              //d < range_n: no fog
      fsub range_n
      fstp tmp
      test byte ptr tmp+3, 80h
      jz f0_mid
      mov byte ptr [edi], 0FFh
      fstp tmp
      jmp f0_next
   f0_mid:
      fsubr range_f
      fmul k
      fistp tmp
      mov eax, tmp
      mov byte ptr [edi], al
   f0_next:
      add esi, ebx
      add edi, ebx
      add edx, ebx
      dec ecx
      jnz f0_loop
      fstp tmp         }
      }
      break;
   case 1:
      {
         float range_f = pCurrentCamera->range_f * lp->range_f_scaled;
         float range_n = range_f * lp->range_n_scaled;
         float k = 255.0f / (range_f - range_n);
         float tmp;
         __asm{
      mov ecx, num
      mov esi, depth
      mov edx, esi
      add edx, 4
      mov edi, fog
      mov ebx, stride
      fld1
      ALIGN 16
   f1_loop:
                              //d = z, or z / w for z in [0, 1)
      fld dword ptr [esi]
      test byte ptr [esi+3], 80h
      jnz f1_d
      fsub st, st(1)
      fstp tmp
      test byte ptr tmp+3, 80h
      fld dword ptr [esi]
      jz f1_d
      fdiv dword ptr [edx]
   f1_d:
                              //d >= range_f: full fog
      fld st(0)
      fsub range_f
      fstp tmp
      test byte ptr tmp+3, 80h
      fld st(0)
      jnz f1_near
      mov byte ptr [edi], 0FFh
      fcompp
      jmp f1_next
   f1_near:
                              //d < range_n: no fog
      fsub range_n
      fstp tmp
      test byte ptr tmp+3, 80h
      jz f1_mid
      mov byte ptr [edi], 0
      fstp tmp
      jmp f1_next
   f1_mid:
      fsubr range_f
      fmul k
      fistp tmp
      mov eax, tmp
      mov byte ptr [edi], 0FFh
      sub byte ptr [edi], al
   f1_next:
      add esi, ebx
      add edi, ebx
      add edx, ebx
      dec ecx
      jnz f1_loop
      fstp tmp         }
      }
      break;
   }
}

//----------------------------                              //swap the byte at offset of buf0 and buf1 if the marker byte before it in buf1
                              // equals test_val; then set the marker to new_val
static inline void SwapByte(unsigned char *buf0, unsigned char *buf1, unsigned int offset, unsigned char test_val,
   unsigned char new_val){
   if(buf1[offset - 1] == test_val){
      unsigned char b = buf0[offset];
      buf0[offset] = buf1[offset];
      buf1[offset] = b;
      buf1[offset - 1] = new_val;
   }
}

// LS3DF 0x10068760
void SwapBytes(unsigned char *buf0, unsigned char *buf1, unsigned int stride, unsigned short *indices,
   unsigned int num_faces, int mode){
   unsigned char test_val, new_val;
   if(!mode){
      test_val = 0;
      new_val = 1;
   }else{
      test_val = 1;
      new_val = 0;
   }
   for(; num_faces; num_faces--, indices += 3){
      SwapByte(buf0, buf1, indices[0] * stride, test_val, new_val);
      SwapByte(buf0, buf1, indices[1] * stride, test_val, new_val);
      SwapByte(buf0, buf1, indices[2] * stride, test_val, new_val);
   }
}