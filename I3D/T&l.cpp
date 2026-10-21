// Vertex transform and lighting helpers (LS3DF.dll, game 1.2). The file name follows LS3D's T&l.obj.

#include "I3D\I3d_math.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_mesh.h"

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
                              //1.0 for the __asm code of this file (in .data, not a compiler constant)
                              //LS3D name; 255 when the device has no D3DTOP_MODULATE2X (IGraph::Init)
                              // (LS3DF 0x100a9474, 0x100a9478: not known yet)
float Float128 = 128.0f;      //LS3DF 0x100a9470
static float tl_one = 1.0f;   //LS3DF 0x100a947c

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
      fld tl_one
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
      fld tl_one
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