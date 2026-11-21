#include "I3d_math.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>

// LS3DF 0x1002cda0
float __cdecl RandFloat(){
   return (float)rand() * (1.0f / RAND_MAX);
}

//----------------------------

// LS3DF 0x1002cdc0
S_matrix I3DAPI RotateXMatrix(float angle){
   S_matrix matrix = *(S_matrix*)I3D_identity_matrix;
   float cosine = (float)cos(angle);
   float sine = (float)sin(angle);
   matrix.m[1][1] = cosine;
   matrix.m[1][2] = sine;
   matrix.m[2][1] = -sine;
   matrix.m[2][2] = cosine;
   return matrix;
}

//----------------------------

// LS3DF 0x1002ce10
S_matrix I3DAPI RotateYMatrix(float angle){
   S_matrix matrix = *(S_matrix*)I3D_identity_matrix;
   float cosine = (float)cos(angle);
   float sine = (float)sin(angle);
   matrix.m[0][0] = cosine;
   matrix.m[0][2] = sine;
   matrix.m[2][0] = -sine;
   matrix.m[2][2] = cosine;
   return matrix;
}

//----------------------------

// LS3DF 0x1002ce60
S_matrix I3DAPI RotateZMatrix(float angle){
   S_matrix matrix = *(S_matrix*)I3D_identity_matrix;
   float cosine = (float)cos(angle);
   float sine = (float)sin(angle);
   matrix.m[0][0] = cosine;
   matrix.m[0][1] = sine;
   matrix.m[1][0] = -sine;
   matrix.m[1][1] = cosine;
   return matrix;
}

//----------------------------

// LS3DF 0x1002ceb0
float I3DAPI S_vector2::AngleTo(const S_vector2 &v) const{
   float f = (float)sqrt((x*x + y*y) * (v.x*v.x + v.y*v.y));
   if(f < MRG_ZERO)
      return 0.0f;
   return (float)acos((v.x*x + v.y*y) / f);
}

//----------------------------

// LS3DF 0x1002cf20
void I3DAPI S_matrix::Identity(){
   memcpy(this, I3D_identity_matrix, sizeof(S_matrix));
}

//----------------------------

// LS3DF 0x1002cf40
S_matrix I3DAPI S_matrix::RotateByMatrix(const S_matrix &m2) const{
   S_matrix rtn;
                              //inline assembly: LS3DF has hand-written code (like operator *, but without
                              // translation; "lea edi, rtn" gives a 4-byte offset, not C++ output)
   __asm{
      mov eax, this
      mov ebx, m2
      lea edi, rtn
      fld dword ptr [eax+0x00]
      mov dword ptr [edi+0x0c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x00]
      fld dword ptr [eax+0x00]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x04]
      fld dword ptr [eax+0x00]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x08]
      fld dword ptr [eax+0x10]
      mov dword ptr [edi+0x1c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x10]
      fld dword ptr [eax+0x10]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x14]
      fld dword ptr [eax+0x10]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x18]
      fld dword ptr [eax+0x20]
      mov dword ptr [edi+0x2c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x20]
      fld dword ptr [eax+0x20]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x24]
      fld dword ptr [eax+0x20]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x28]
      fld dword ptr [eax+0x30]
      mov dword ptr [edi+0x3c], 0x3f800000
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x30]
      fld dword ptr [eax+0x30]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x34]
      fld dword ptr [eax+0x30]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x38]
   }
   return rtn;
}

//----------------------------

// LS3DF 0x1002d0b0
bool I3DAPI S_matrix::Inverse(const S_matrix &m1){
                              //first column of the adjugate of the 3x3 part
   m[0][0] = m1.m[1][1] * m1.m[2][2] - m1.m[2][1] * m1.m[1][2];
   m[1][0] = m1.m[2][2] * m1.m[1][0] - m1.m[2][0] * m1.m[1][2];
   m[2][0] = m1.m[2][1] * m1.m[1][0] - m1.m[1][1] * m1.m[2][0];
   float det = m1.m[0][0] * m[0][0] - m[1][0] * m1.m[0][1] + m[2][0] * m1.m[0][2];
   if(fabs(det) < MRG_ZERO){
      *this = *(S_matrix*)I3D_identity_matrix;
      return false;
   }
                              //as D3DMath_MatrixInvert (DirectX SDK samples): '-inv_det * (...)' gives
                              // LS3DF's operand order in the translation sums
   float inv_det = 1.0f / det;
   m[0][0] = inv_det * m[0][0];
   m[0][1] = -inv_det * (m1.m[2][2] * m1.m[0][1] - m1.m[2][1] * m1.m[0][2]);
   m[0][2] = inv_det * (m1.m[1][2] * m1.m[0][1] - m1.m[0][2] * m1.m[1][1]);
   m[0][3] = 0.0f;
   m[1][0] = -inv_det * m[1][0];
   m[1][1] = inv_det * (m1.m[0][0] * m1.m[2][2] - m1.m[0][2] * m1.m[2][0]);
   m[1][2] = -inv_det * (m1.m[0][0] * m1.m[1][2] - m1.m[0][2] * m1.m[1][0]);
   m[1][3] = 0.0f;
   m[2][0] = inv_det * m[2][0];
   m[2][1] = -inv_det * (m1.m[2][1] * m1.m[0][0] - m1.m[2][0] * m1.m[0][1]);
   m[2][2] = inv_det * (m1.m[1][1] * m1.m[0][0] - m1.m[1][0] * m1.m[0][1]);
   m[2][3] = 0.0f;
                              //translation: -(position rotated by the inverse)
   m[3][0] = -(m1.m[3][0] * m[0][0] + m1.m[3][1] * m[1][0] + m1.m[3][2] * m[2][0]);
   m[3][1] = -(m1.m[3][0] * m[0][1] + m1.m[3][1] * m[1][1] + m1.m[3][2] * m[2][1]);
   m[3][2] = -(m1.m[3][0] * m[0][2] + m1.m[3][1] * m[1][2] + m1.m[3][2] * m[2][2]);
   m[3][3] = 1.0f;
   return true;
}

//----------------------------

// LS3DF 0x1002d220
S_matrix &I3DAPI S_matrix::operator *=(const S_matrix &m2){
   S_matrix tmp;
   S_matrix *tmp_ptr = &tmp;
                              //inline assembly: the same hand-written code as operator * (Insanity3D's
                              // S_matrix::Make inlined)
   __asm{
      mov eax, this
      mov ebx, m2
      mov edi, tmp_ptr
      fld dword ptr [eax+0x00]
      mov dword ptr [edi+0x0c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x00]

      fld dword ptr [eax+0x00]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x04]

      fld dword ptr [eax+0x00]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x08]

      fld dword ptr [eax+0x10]
      mov dword ptr [edi+0x1c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x10]

      fld dword ptr [eax+0x10]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x14]

      fld dword ptr [eax+0x10]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x18]

      fld dword ptr [eax+0x20]
      mov dword ptr [edi+0x2c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x20]

      fld dword ptr [eax+0x20]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x24]

      fld dword ptr [eax+0x20]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x28]

      fld dword ptr [eax+0x30]
      mov dword ptr [edi+0x3c], 0x3f800000
      fmul dword ptr [ebx+0x00]
      fadd dword ptr [ebx+0x30]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x30]

      fld dword ptr [eax+0x30]
      fmul dword ptr [ebx+0x04]
      fadd dword ptr [ebx+0x34]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x34]

      fld dword ptr [eax+0x30]
      fmul dword ptr [ebx+0x08]
      fadd dword ptr [ebx+0x38]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x38]
   }
   *this = tmp;
   return *this;
}

//----------------------------

// LS3DF 0x1002d3a0
S_matrix I3DAPI S_matrix::operator *(const S_matrix &m2) const{
   S_matrix rtn;
   S_matrix *rtn_ptr = &rtn;
                              //inline assembly (Insanity3D's S_matrix::Make): LS3DF has this hand-written
                              // code (3x4 multiply, fourth column set to 0, 0, 0, 1)
   __asm{
      mov eax, this
      mov ebx, m2
      mov edi, rtn_ptr

      fld dword ptr [eax+0x00]
      mov dword ptr [edi+0x0c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x00]

      fld dword ptr [eax+0x00]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x04]

      fld dword ptr [eax+0x00]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x08]

      fld dword ptr [eax+0x10]
      mov dword ptr [edi+0x1c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x10]

      fld dword ptr [eax+0x10]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x14]

      fld dword ptr [eax+0x10]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x18]

      fld dword ptr [eax+0x20]
      mov dword ptr [edi+0x2c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x20]

      fld dword ptr [eax+0x20]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x24]

      fld dword ptr [eax+0x20]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x28]

      fld dword ptr [eax+0x30]
      mov dword ptr [edi+0x3c], 0x3f800000
      fmul dword ptr [ebx+0x00]
      fadd dword ptr [ebx+0x30]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x30]

      fld dword ptr [eax+0x30]
      fmul dword ptr [ebx+0x04]
      fadd dword ptr [ebx+0x34]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x34]

      fld dword ptr [eax+0x30]
      fmul dword ptr [ebx+0x08]
      fadd dword ptr [ebx+0x38]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x38]
   }
   return rtn;
}

//----------------------------

// LS3DF 0x1002d520
S_matrix I3DAPI S_matrix::Mult4X4(const S_matrix &m2) const{
   S_matrix rtn;
   S_matrix *rtn_ptr = &rtn;
                              //inline assembly: LS3DF has hand-written code (full 4x4 multiply, the same
                              // as in Make4X4)
   __asm{
      mov esi, this
      mov edi, m2
      mov eax, rtn_ptr
      fld dword ptr [esi+0x00]
      fmul dword ptr [edi+0x00]
      fld dword ptr [esi+0x04]
      fmul dword ptr [edi+0x10]
      fld dword ptr [esi+0x08]
      fmul dword ptr [edi+0x20]
      fld dword ptr [esi+0x0c]
      fmul dword ptr [edi+0x30]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x00]
      fld dword ptr [esi+0x00]
      fmul dword ptr [edi+0x04]
      fld dword ptr [esi+0x04]
      fmul dword ptr [edi+0x14]
      fld dword ptr [esi+0x08]
      fmul dword ptr [edi+0x24]
      fld dword ptr [esi+0x0c]
      fmul dword ptr [edi+0x34]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x04]
      fld dword ptr [esi+0x00]
      fmul dword ptr [edi+0x08]
      fld dword ptr [esi+0x04]
      fmul dword ptr [edi+0x18]
      fld dword ptr [esi+0x08]
      fmul dword ptr [edi+0x28]
      fld dword ptr [esi+0x0c]
      fmul dword ptr [edi+0x38]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x08]
      fld dword ptr [esi+0x00]
      fmul dword ptr [edi+0x0c]
      fld dword ptr [esi+0x04]
      fmul dword ptr [edi+0x1c]
      fld dword ptr [esi+0x08]
      fmul dword ptr [edi+0x2c]
      fld dword ptr [esi+0x0c]
      fmul dword ptr [edi+0x3c]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x0c]
      fld dword ptr [esi+0x10]
      fmul dword ptr [edi+0x00]
      fld dword ptr [esi+0x14]
      fmul dword ptr [edi+0x10]
      fld dword ptr [esi+0x18]
      fmul dword ptr [edi+0x20]
      fld dword ptr [esi+0x1c]
      fmul dword ptr [edi+0x30]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x10]
      fld dword ptr [esi+0x10]
      fmul dword ptr [edi+0x04]
      fld dword ptr [esi+0x14]
      fmul dword ptr [edi+0x14]
      fld dword ptr [esi+0x18]
      fmul dword ptr [edi+0x24]
      fld dword ptr [esi+0x1c]
      fmul dword ptr [edi+0x34]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x14]
      fld dword ptr [esi+0x10]
      fmul dword ptr [edi+0x08]
      fld dword ptr [esi+0x14]
      fmul dword ptr [edi+0x18]
      fld dword ptr [esi+0x18]
      fmul dword ptr [edi+0x28]
      fld dword ptr [esi+0x1c]
      fmul dword ptr [edi+0x38]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x18]
      fld dword ptr [esi+0x10]
      fmul dword ptr [edi+0x0c]
      fld dword ptr [esi+0x14]
      fmul dword ptr [edi+0x1c]
      fld dword ptr [esi+0x18]
      fmul dword ptr [edi+0x2c]
      fld dword ptr [esi+0x1c]
      fmul dword ptr [edi+0x3c]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x1c]
      fld dword ptr [esi+0x20]
      fmul dword ptr [edi+0x00]
      fld dword ptr [esi+0x24]
      fmul dword ptr [edi+0x10]
      fld dword ptr [esi+0x28]
      fmul dword ptr [edi+0x20]
      fld dword ptr [esi+0x2c]
      fmul dword ptr [edi+0x30]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x20]
      fld dword ptr [esi+0x20]
      fmul dword ptr [edi+0x04]
      fld dword ptr [esi+0x24]
      fmul dword ptr [edi+0x14]
      fld dword ptr [esi+0x28]
      fmul dword ptr [edi+0x24]
      fld dword ptr [esi+0x2c]
      fmul dword ptr [edi+0x34]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x24]
      fld dword ptr [esi+0x20]
      fmul dword ptr [edi+0x08]
      fld dword ptr [esi+0x24]
      fmul dword ptr [edi+0x18]
      fld dword ptr [esi+0x28]
      fmul dword ptr [edi+0x28]
      fld dword ptr [esi+0x2c]
      fmul dword ptr [edi+0x38]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x28]
      fld dword ptr [esi+0x20]
      fmul dword ptr [edi+0x0c]
      fld dword ptr [esi+0x24]
      fmul dword ptr [edi+0x1c]
      fld dword ptr [esi+0x28]
      fmul dword ptr [edi+0x2c]
      fld dword ptr [esi+0x2c]
      fmul dword ptr [edi+0x3c]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x2c]
      fld dword ptr [esi+0x30]
      fmul dword ptr [edi+0x00]
      fld dword ptr [esi+0x34]
      fmul dword ptr [edi+0x10]
      fld dword ptr [esi+0x38]
      fmul dword ptr [edi+0x20]
      fld dword ptr [esi+0x3c]
      fmul dword ptr [edi+0x30]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x30]
      fld dword ptr [esi+0x30]
      fmul dword ptr [edi+0x04]
      fld dword ptr [esi+0x34]
      fmul dword ptr [edi+0x14]
      fld dword ptr [esi+0x38]
      fmul dword ptr [edi+0x24]
      fld dword ptr [esi+0x3c]
      fmul dword ptr [edi+0x34]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x34]
      fld dword ptr [esi+0x30]
      fmul dword ptr [edi+0x08]
      fld dword ptr [esi+0x34]
      fmul dword ptr [edi+0x18]
      fld dword ptr [esi+0x38]
      fmul dword ptr [edi+0x28]
      fld dword ptr [esi+0x3c]
      fmul dword ptr [edi+0x38]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x38]
      fld dword ptr [esi+0x30]
      fmul dword ptr [edi+0x0c]
      fld dword ptr [esi+0x34]
      fmul dword ptr [edi+0x1c]
      fld dword ptr [esi+0x38]
      fmul dword ptr [edi+0x2c]
      fld dword ptr [esi+0x3c]
      fmul dword ptr [edi+0x3c]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x3c]
   }
   return rtn;
}

//----------------------------

// LS3DF 0x1002d780
S_matrix &S_matrix::Make4X4(const S_matrix &m1, const S_matrix &m2){
                              //inline assembly: LS3DF has hand-written code (this is stored to the stack
                              // and reloaded, which C++ code doesn't do); *this = m1 * m2 (full 4x4)
   __asm{
      mov esi, m1
      mov edi, m2
      mov eax, this
      fld dword ptr [esi+0x00]
      fmul dword ptr [edi+0x00]
      fld dword ptr [esi+0x04]
      fmul dword ptr [edi+0x10]
      fld dword ptr [esi+0x08]
      fmul dword ptr [edi+0x20]
      fld dword ptr [esi+0x0c]
      fmul dword ptr [edi+0x30]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x00]
      fld dword ptr [esi+0x00]
      fmul dword ptr [edi+0x04]
      fld dword ptr [esi+0x04]
      fmul dword ptr [edi+0x14]
      fld dword ptr [esi+0x08]
      fmul dword ptr [edi+0x24]
      fld dword ptr [esi+0x0c]
      fmul dword ptr [edi+0x34]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x04]
      fld dword ptr [esi+0x00]
      fmul dword ptr [edi+0x08]
      fld dword ptr [esi+0x04]
      fmul dword ptr [edi+0x18]
      fld dword ptr [esi+0x08]
      fmul dword ptr [edi+0x28]
      fld dword ptr [esi+0x0c]
      fmul dword ptr [edi+0x38]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x08]
      fld dword ptr [esi+0x00]
      fmul dword ptr [edi+0x0c]
      fld dword ptr [esi+0x04]
      fmul dword ptr [edi+0x1c]
      fld dword ptr [esi+0x08]
      fmul dword ptr [edi+0x2c]
      fld dword ptr [esi+0x0c]
      fmul dword ptr [edi+0x3c]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x0c]
      fld dword ptr [esi+0x10]
      fmul dword ptr [edi+0x00]
      fld dword ptr [esi+0x14]
      fmul dword ptr [edi+0x10]
      fld dword ptr [esi+0x18]
      fmul dword ptr [edi+0x20]
      fld dword ptr [esi+0x1c]
      fmul dword ptr [edi+0x30]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x10]
      fld dword ptr [esi+0x10]
      fmul dword ptr [edi+0x04]
      fld dword ptr [esi+0x14]
      fmul dword ptr [edi+0x14]
      fld dword ptr [esi+0x18]
      fmul dword ptr [edi+0x24]
      fld dword ptr [esi+0x1c]
      fmul dword ptr [edi+0x34]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x14]
      fld dword ptr [esi+0x10]
      fmul dword ptr [edi+0x08]
      fld dword ptr [esi+0x14]
      fmul dword ptr [edi+0x18]
      fld dword ptr [esi+0x18]
      fmul dword ptr [edi+0x28]
      fld dword ptr [esi+0x1c]
      fmul dword ptr [edi+0x38]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x18]
      fld dword ptr [esi+0x10]
      fmul dword ptr [edi+0x0c]
      fld dword ptr [esi+0x14]
      fmul dword ptr [edi+0x1c]
      fld dword ptr [esi+0x18]
      fmul dword ptr [edi+0x2c]
      fld dword ptr [esi+0x1c]
      fmul dword ptr [edi+0x3c]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x1c]
      fld dword ptr [esi+0x20]
      fmul dword ptr [edi+0x00]
      fld dword ptr [esi+0x24]
      fmul dword ptr [edi+0x10]
      fld dword ptr [esi+0x28]
      fmul dword ptr [edi+0x20]
      fld dword ptr [esi+0x2c]
      fmul dword ptr [edi+0x30]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x20]
      fld dword ptr [esi+0x20]
      fmul dword ptr [edi+0x04]
      fld dword ptr [esi+0x24]
      fmul dword ptr [edi+0x14]
      fld dword ptr [esi+0x28]
      fmul dword ptr [edi+0x24]
      fld dword ptr [esi+0x2c]
      fmul dword ptr [edi+0x34]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x24]
      fld dword ptr [esi+0x20]
      fmul dword ptr [edi+0x08]
      fld dword ptr [esi+0x24]
      fmul dword ptr [edi+0x18]
      fld dword ptr [esi+0x28]
      fmul dword ptr [edi+0x28]
      fld dword ptr [esi+0x2c]
      fmul dword ptr [edi+0x38]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x28]
      fld dword ptr [esi+0x20]
      fmul dword ptr [edi+0x0c]
      fld dword ptr [esi+0x24]
      fmul dword ptr [edi+0x1c]
      fld dword ptr [esi+0x28]
      fmul dword ptr [edi+0x2c]
      fld dword ptr [esi+0x2c]
      fmul dword ptr [edi+0x3c]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x2c]
      fld dword ptr [esi+0x30]
      fmul dword ptr [edi+0x00]
      fld dword ptr [esi+0x34]
      fmul dword ptr [edi+0x10]
      fld dword ptr [esi+0x38]
      fmul dword ptr [edi+0x20]
      fld dword ptr [esi+0x3c]
      fmul dword ptr [edi+0x30]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x30]
      fld dword ptr [esi+0x30]
      fmul dword ptr [edi+0x04]
      fld dword ptr [esi+0x34]
      fmul dword ptr [edi+0x14]
      fld dword ptr [esi+0x38]
      fmul dword ptr [edi+0x24]
      fld dword ptr [esi+0x3c]
      fmul dword ptr [edi+0x34]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x34]
      fld dword ptr [esi+0x30]
      fmul dword ptr [edi+0x08]
      fld dword ptr [esi+0x34]
      fmul dword ptr [edi+0x18]
      fld dword ptr [esi+0x38]
      fmul dword ptr [edi+0x28]
      fld dword ptr [esi+0x3c]
      fmul dword ptr [edi+0x38]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x38]
      fld dword ptr [esi+0x30]
      fmul dword ptr [edi+0x0c]
      fld dword ptr [esi+0x34]
      fmul dword ptr [edi+0x1c]
      fld dword ptr [esi+0x38]
      fmul dword ptr [edi+0x2c]
      fld dword ptr [esi+0x3c]
      fmul dword ptr [edi+0x3c]
      faddp st(1), st
      fxch st(2)
      faddp st(1), st
      faddp st(1), st
      fstp dword ptr [eax+0x3c]
   }
   return *this;
}

//----------------------------

// LS3DF 0x1002d9d0
void I3DAPI S_matrix::SetDir(const S_vector &dir){
   *this = *(S_matrix*)I3D_identity_matrix;
   S_vector &right = (S_vector&)m[0];
   ((S_vector&)m[2]).SetNormalized(dir);
                              //right vector in the xz plane, perpendicular to dir
                              // (written with m[0]: with "right" the operand order of the cross product
                              // below differs)
   float sq = dir.z * dir.z + dir.x * dir.x;
   if(sq > MRG_ZERO){
      if(fabs(sq - 1.0f) < MRG_ZERO){
         m[0][0] = dir.z;
         m[0][2] = -dir.x;
      }else{
         float inv_mag = 1.0f / (float)sqrt(sq);
         m[0][0] = inv_mag * dir.z;
         m[0][2] = -(inv_mag * dir.x);
      }
   }
   if(fabs(dir.z) + fabs(dir.x) > MRG_ZERO)
      ((S_vector&)m[0]).SetNormalized(S_vector(dir.z, 0.0f, -dir.x));
   S_vector &up = (S_vector&)m[1];
   up = -right.Cross(dir);
}

//----------------------------

                              //the out-of-line calls of the S_vector constructor, Dot, SetNormalized and
                              // Cross come from VC6's inline budget; the second 'if' with Dot instead of
                              // Square gives the first Square's operand order
// LS3DF 0x1002dcf0
void I3DAPI S_matrix::SetDir3(const S_vector &dir, const S_vector &up){
   ((S_vector&)m[2]).SetNormalized(dir);
                              //up without its part along dir
   S_vector up_dir = up - (S_vector&)m[2] * ((S_vector&)m[2]).Dot(up);
   if(up_dir.Square() < MRG_ZERO){
                              //up parallel to dir: try the z axis, then the y axis
      up_dir = S_vector(0.0f, 0.0f, 1.0f) - (S_vector&)m[2] * m[2][2];
      if(up_dir.Dot(up_dir) < MRG_ZERO){
         up_dir = S_vector(0.0f, 1.0f, 0.0f) - (S_vector&)m[2] * m[2][1];
         if(up_dir.Dot(up_dir) < MRG_ZERO)
            up_dir = S_vector(0.0f, 1.0f, 0.0f);
      }
   }
   ((S_vector&)m[1]).SetNormalized(up_dir);
   ((S_vector&)m[0]).SetNormalized(up_dir.Cross(dir));
}

//----------------------------

// LS3DF 0x1002e030
void I3DAPI S_matrix::SetDir(const S_vector &dir, const S_vector &up){
   SetDir3(dir, up);
   m[0][3] = 0.0f;
   m[1][3] = 0.0f;
   m[2][3] = 0.0f;
   m[3][0] = 0.0f;
   m[3][1] = 0.0f;
   m[3][2] = 0.0f;
   m[3][3] = 1.0f;
}

//----------------------------

// LS3DF 0x1002e070
void I3DAPI S_matrix::SetRot3(const S_quat &q){
   if(fabs(q.s) >= 1.0 - MRG_ZERO){
                              //no rotation: identity 3x3 part
      (S_vector&)m[0] = (*(S_matrix*)I3D_identity_matrix)(0);
      (S_vector&)m[1] = (*(S_matrix*)I3D_identity_matrix)(1);
      (S_vector&)m[2] = (*(S_matrix*)I3D_identity_matrix)(2);
      return;
   }
   float x2 = q.v.x + q.v.x;
   float y2 = q.v.y + q.v.y;
   float z2 = q.v.z + q.v.z;
   float xx = q.v.x * x2;
   float xy = q.v.x * y2;
   float xz = q.v.x * z2;
   float yy = q.v.y * y2;
   float yz = q.v.y * z2;
   float zz = q.v.z * z2;
   float wx = q.s * x2;
   float wy = q.s * y2;
   float wz = q.s * z2;
   m[0][0] = 1.0f - (yy + zz);
   m[0][1] = xy - wz;
   m[0][2] = xz + wy;
   m[1][0] = xy + wz;
   m[1][1] = 1.0f - (xx + zz);
   m[1][2] = yz - wx;
   m[2][0] = xz - wy;
   m[2][1] = yz + wx;
   m[2][2] = 1.0f - (xx + yy);
}

//----------------------------

// LS3DF 0x1002e1c0
void I3DAPI S_matrix::SetRot(const S_quat &q){
   SetRot3(q);
   m[0][3] = 0.0f;
   m[1][3] = 0.0f;
   m[2][3] = 0.0f;
   m[3][0] = 0.0f;
   m[3][1] = 0.0f;
   m[3][2] = 0.0f;
   m[3][3] = 1.0f;
}

//----------------------------
                              //normalize column i of the 3x3 part (unchanged when already about unit length)
static inline void NormalizeColumn(S_matrix &mat, int i){
   float sq = mat.m[0][i] * mat.m[0][i] + mat.m[1][i] * mat.m[1][i] + mat.m[2][i] * mat.m[2][i];
   if(fabs(sq - 1.0f) > MRG_ZERO){
      float inv_mag = 1.0f / (float)sqrt(sq);
      mat.m[0][i] *= inv_mag;
      mat.m[1][i] *= inv_mag;
      mat.m[2][i] *= inv_mag;
   }
}

// LS3DF 0x1002e1f0
void I3DAPI S_matrix::SetRot(const S_matrix &mat){
   (S_vector&)m[0] = (const S_vector&)mat.m[0];
   (S_vector&)m[1] = (const S_vector&)mat.m[1];
   (S_vector&)m[2] = (const S_vector&)mat.m[2];
   NormalizeColumn(*this, 0);
   NormalizeColumn(*this, 1);
   NormalizeColumn(*this, 2);
   m[0][3] = 0.0f;
   m[1][3] = 0.0f;
   m[2][3] = 0.0f;
   m[3][0] = 0.0f;
   m[3][1] = 0.0f;
   m[3][2] = 0.0f;
   m[3][3] = 1.0f;
}

//----------------------------

                              //inline: S_quat::Make(const S_matrix&) inlines it (its Magnitude and
                              // S_vector constructor calls stay out of line there)
// LS3DF 0x1002e3a0
inline S_vector I3DAPI S_matrix::GetScale() const{
   return S_vector(((const S_vector&)m[0]).Magnitude(), ((const S_vector&)m[1]).Magnitude(),
      ((const S_vector&)m[2]).Magnitude());
}

//----------------------------

// LS3DF 0x1002e510
S_vector I3DAPI S_matrix::GetScale2() const{
   return S_vector(((const S_vector*)m[0])->Square(), ((const S_vector*)m[1])->Square(),
      ((const S_vector*)m[2])->Square());
}

//----------------------------

// LS3DF 0x1002e580
float I3DAPI S_matrix::GetUScale() const{
   float scale_x = ((const S_vector&)m[0]).Magnitude();
   float scale_y = ((const S_vector&)m[1]).Magnitude();
   float scale_z = ((const S_vector&)m[2]).Magnitude();
   return (scale_x + scale_y + scale_z) * (1.0f / 3.0f);
}

//----------------------------

// LS3DF 0x1002e710
float I3DAPI S_vector::CosAngleTo(const S_vector &v) const{
                              //no (float) cast on sqrt: the division is done in double (see docs/ghidra.md)
   float cosine = Dot(v) / sqrt(Square() * v.Square());
   return (float)sqrt((cosine + 1.0f) * 0.5f);
}

//----------------------------


template<class T> inline const T &Min(const T &a, const T &b){ return (a < b) ? a : b; }
template<class T> inline const T &Max(const T &a, const T &b){ return (a > b) ? a : b; }

// LS3DF 0x1002e7a0
float I3DAPI S_vector::AngleTo(const S_vector &v) const{
   float f = Magnitude() * v.Magnitude();
   if(f < MRG_ZERO)
      return 0.0f;
   float cosine = Dot(v) / f;
   return (float)acos(Min(Max(cosine, -1.0f), 1.0f));
}

//----------------------------

// LS3DF 0x1002e920
S_vector &I3DAPI S_vector::operator *=(const S_matrix &m){
   float x1 = x * m.m[0][0] + y * m.m[1][0] + z * m.m[2][0] + m.m[3][0];
   float y1 = x * m.m[0][1] + y * m.m[1][1] + z * m.m[2][1] + m.m[3][1];
   float z1 = x * m.m[0][2] + y * m.m[1][2] + z * m.m[2][2] + m.m[3][2];
                              //this store order gives LS3DF's code
   z = z1;
   x = x1;
   y = y1;
   return *this;
}

//----------------------------

// LS3DF 0x1002e980
S_vector I3DAPI S_vector::operator *(const S_matrix &m) const{
   S_vector rtn;
                              //inline assembly (as in Insanity3D): LS3DF addresses the local with a 32-bit displacement, which only the inline assembler emits
   __asm{
      mov eax, this
      mov edx, m
      lea esi, rtn

      fld dword ptr [eax+0]
      fmul dword ptr [edx+0x00]
      fadd dword ptr [edx+0x30]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x10]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x20]
      faddp st(1), st
      fstp dword ptr [esi+0]

      fld dword ptr [eax+0]
      fmul dword ptr [edx+0x04]
      fadd dword ptr [edx+0x34]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x14]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x24]
      faddp st(1), st
      fstp dword ptr [esi+4]

      fld dword ptr [eax+0]
      fmul dword ptr [edx+0x08]
      fadd dword ptr [edx+0x38]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x18]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x28]
      faddp st(1), st
      fstp dword ptr [esi+8]
   }
   return rtn;
}

//----------------------------

// LS3DF 0x1002ea10
S_vector I3DAPI S_vector::RotateByMatrix(const S_matrix &m) const{
   S_vector rtn;
                              //inline assembly (as in Insanity3D): LS3DF addresses the local with a 32-bit displacement, which only the inline assembler emits
   __asm{
      mov eax, this
      mov edx, m
      lea esi, rtn

      fld dword ptr [eax]
      fmul dword ptr [edx+0x00]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x10]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x20]
      faddp st(1), st
      fstp dword ptr [esi]

      fld dword ptr [eax]
      fmul dword ptr [edx+0x04]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x14]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x24]
      faddp st(1), st
      fstp dword ptr [esi+4]

      fld dword ptr [eax]
      fmul dword ptr [edx+0x08]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x18]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x28]
      faddp st(1), st
      fstp dword ptr [esi+8]
   }
   return rtn;
}

//----------------------------

// LS3DF 0x1002eab0
S_vector I3DAPI S_vector::RotateByNormMatrix(const S_matrix &m) const{
   S_vector rtn;
                              //inline assembly (as in Insanity3D, same as RotateByMatrix): LS3DF addresses the local with a 32-bit displacement, which only the inline assembler emits
   __asm{
      mov eax, this
      mov edx, m
      lea esi, rtn

      fld dword ptr [eax]
      fmul dword ptr [edx+0x00]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x10]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x20]
      faddp st(1), st
      fstp dword ptr [esi]

      fld dword ptr [eax]
      fmul dword ptr [edx+0x04]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x14]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x24]
      faddp st(1), st
      fstp dword ptr [esi+4]

      fld dword ptr [eax]
      fmul dword ptr [edx+0x08]
      fld dword ptr [eax+4]
      fmul dword ptr [edx+0x18]
      faddp st(1), st
      fld dword ptr [eax+8]
      fmul dword ptr [edx+0x28]
      faddp st(1), st
      fstp dword ptr [esi+8]
   }
                              //remove the scale: divide by the length of each matrix column
   float sq = m.m[0][0] * m.m[0][0] + m.m[1][0] * m.m[1][0] + m.m[2][0] * m.m[2][0];
   if(fabs(sq - 1.0f) > MRG_ZERO)
      rtn.x /= (float)sqrt(sq);
   sq = m.m[0][1] * m.m[0][1] + m.m[1][1] * m.m[1][1] + m.m[2][1] * m.m[2][1];
   if(fabs(sq - 1.0f) > MRG_ZERO)
      rtn.y /= (float)sqrt(sq);
   sq = m.m[0][2] * m.m[0][2] + m.m[1][2] * m.m[1][2] + m.m[2][2] * m.m[2][2];
   if(fabs(sq - 1.0f) > MRG_ZERO)
      rtn.z /= (float)sqrt(sq);
   return rtn;
}

//----------------------------

// LS3DF 0x1002ec00
S_matrix I3DAPI S_quat::RotationMatrix() const{
   S_matrix rtn;
   if(fabs(s) >= 1.0f){
                              //no rotation
      rtn = *(S_matrix*)I3D_identity_matrix;
                              //separate return: one shared return orders the final copy differently
      return rtn;
   }
   float x2 = v.x + v.x;
   float y2 = v.y + v.y;
   float z2 = v.z + v.z;
   float xx = v.x * x2;
   float xy = v.x * y2;
   float xz = v.x * z2;
   float yy = v.y * y2;
   float yz = v.y * z2;
   float zz = v.z * z2;
   float wx = s * x2;
   float wy = s * y2;
   float wz = s * z2;
   rtn.m[0][0] = 1.0f - (yy + zz);
   rtn.m[0][1] = xy - wz;
   rtn.m[0][2] = xz + wy;
   rtn.m[1][0] = xy + wz;
   rtn.m[1][1] = 1.0f - (xx + zz);
   rtn.m[1][2] = yz - wx;
   rtn.m[2][0] = xz - wy;
   rtn.m[2][1] = yz + wx;
   rtn.m[2][2] = 1.0f - (xx + yy);
   rtn.m[0][3] = 0.0f;
   rtn.m[1][3] = 0.0f;
   rtn.m[2][3] = 0.0f;
   rtn.m[3][0] = 0.0f;
   rtn.m[3][1] = 0.0f;
   rtn.m[3][2] = 0.0f;
   rtn.m[3][3] = 1.0f;
   return rtn;
}

//----------------------------

// LS3DF 0x1002ed60
S_vector I3DAPI S_quat::GetDir() const{
   if(fabs(s) >= 1.0f)
      return S_vector(0.0f, 0.0f, 1.0f);
   float x2 = v.x + v.x;
   float y2 = v.y + v.y;
   float z2 = v.z + v.z;
   float xx = v.x * x2;
   float yy = v.y * y2;
   float yz = v.y * z2;
   float wx = s * x2;
   float xz = v.x * z2;
   float wy = s * y2;
   return S_vector(xz - wy, yz + wx, 1.0f - (xx + yy));
}

//----------------------------

// LS3DF 0x1002ee00
void I3DAPI S_quat::Make(const S_vector &axis, float angle){
   float half_angle = angle * 0.5f;
   s = (float)cos(half_angle);
   v = axis * (float)sin(half_angle);
                              //normalize
   float sq = Dot(*this);
   if(fabs(sq - 1.0f) < MRG_ZERO)
      return;
                              //this form (else, named mag) puts it over VC6's size limit: called out of
                              // line in S_quat::Make(const S_matrix&) as in LS3DF
   if(sq < MRG_ZERO){
      v.Zero();
      s = 1.0f;
   }else{
      float mag = (float)sqrt(sq);
      float inv_mag = 1.0f / mag;
      v *= inv_mag;
      s *= inv_mag;
   }
}

//----------------------------


                              //not 100%: operand order of one product in repair row 1 (m(2).x * m(0).y);
                              // up and dir are unused, but removing them changes the inline decisions
// LS3DF 0x1002eef0
void I3DAPI S_quat::Make(const S_matrix &m){
                              //m is a rotation matrix with rows as axes: row 0 = right (X axis),
                              // row 1 = up (Y axis), row 2 = dir (Z axis). It may be scaled or damaged.
                              //MRG_ZERO = 1e-8, "almost parallel" limit = 1.0 - MRG_ZERO (double).

                              //--- 1. row lengths ---
                              //len0, len1, len2 = S_vector::Magnitude of row 0, 1, 2 (called in the order
                              // row 2, row 1, row 0; each returns 0 if its square sum < MRG_ZERO, 1 if the
                              // square sum is within MRG_ZERO of 1, else sqrt of the square sum).
                              //The three lengths are put into an S_vector (S_vector constructor).

                              //--- 2. empty matrix ---
                              //if len0 + len1 + len2 < MRG_ZERO: *this = identity (s = 1, v = 0,0,0). Done.

                              //--- 3. damaged matrix: some row is almost zero ---
                              //if len0 * len1 * len2 < MRG_ZERO:
                              //   copy = whole matrix m (16 floats). Rows of copy are rebuilt like this:
                              //   if len0 < MRG_ZERO:
                              //      copy row 0 = row 1 x row 2 (cross product, rows of m, not normalized)
                              //      len0 = length of that row (same rule as S_vector::Magnitude)
                              //      if len0 < MRG_ZERO: copy row 0 = (1, 0, 0), len0 = 1
                              //   if len1 < MRG_ZERO:
                              //      copy row 1 = row 0 x row 2 (rows of m, not the rebuilt ones; this is the
                              //      opposite sign of row 2 x row 0, as in LS3DF)
                              //      len1 = length of that row, if len1 < MRG_ZERO: copy row 1 = (0, 1, 0), len1 = 1
                              //   if len2 < MRG_ZERO:
                              //      copy row 2 = row 0 x row 1 (rows of m)
                              //      len2 = length of that row, if len2 < MRG_ZERO: copy row 2 = (0, 0, 1), len2 = 1
                              //   Then S_vector::Magnitude of the rows of copy is taken again (row 2, row 1,
                              //   row 0).
                              //   If the product of the three lengths >= MRG_ZERO: *this = S_quat::Make(copy)
                              //   (this same function, called for copy). Done.
                              //   Else: *this = identity. Done.

                              //--- 4. normal matrix: two rotations, q1 * q2 ---
                              //inv_x = 1 / len0, inv_y = 1 / len1 (the length of row 2 is not used)
                              //right = row 0 * inv_x, up = row 1 * inv_y (unit vectors)
                              //sum = right + up. right is not kept; it is later taken again as sum - up.
                              //
                              //q1 = rotation that turns the Y axis into up (row 1 of its matrix is up):
                              //   if |up.y| >= 1.0 - MRG_ZERO (up is parallel to the Y axis):
                              //      if up.y > 0: q1 = identity (s = 1, v = 0,0,0)
                              //      else: q1 = half turn around the Z axis (s = 0, v = 0,0,1)
                              //   else:
                              //      axis = (up.z, 0, -up.x) (= Y x up), sq = up.z * up.z + up.x * up.x
                              //      if |sq - 1| >= MRG_ZERO:
                              //         if sq >= MRG_ZERO: axis = axis * (1 / sqrt(sq))
                              //         else (others stay as they are): if axis.x != 0: axis.x = 1 or -1 (its
                              //            sign); else if axis.z != 0: axis.z = 1 or -1; else axis.y = 1
                              //      axis = -axis
                              //      angle = acos(up.y) (__CIacos)
                              //      q1 = S_quat::Make(axis, angle) (axis and angle version)
                              //
                              //sum1 = row 0 + row 1 of the matrix of q1, made with the formulas of
                              // S_quat::RotationMatrix (only these two rows are computed, and only their sum):
                              //   if |q1.s| >= 1: sum1 = (1, 1, 0)
                              //   else, with x2 = 2 * q1.v.x, y2 = 2 * q1.v.y, z2 = 2 * q1.v.z:
                              //      sum1.x = (1 - (q1.v.y * y2 + q1.v.z * z2)) + (q1.v.x * y2 + q1.s * z2)
                              //      sum1.y = (q1.v.x * y2 - q1.s * z2) + (1 - (q1.v.x * x2 + q1.v.z * z2))
                              //      sum1.z = (q1.v.x * z2 + q1.s * y2) + (q1.v.y * z2 - q1.s * x2)
                              //x1 = sum1 - up (the X axis after q1, row 0 of the matrix of q1)
                              //right = sum - up
                              //d = right . x1 (dot product, cosine of the angle between them)
                              //
                              //q2 = rotation around up that turns x1 into right:
                              //   if |d| >= 1.0 - MRG_ZERO (x1 and right are parallel or opposite):
                              //      t = sum . (up x x1) (dot product with cross product)
                              //      angle = (d <= 0) ? PI : 0
                              //      if t <= 0: q2 = S_quat::Make(up, angle)
                              //      else: q2 = S_quat::Make(-up, angle)
                              //   else:
                              //      axis = x1 x right (cross product), sq = square sum of axis
                              //      if |sq - 1| >= MRG_ZERO:
                              //         if sq >= MRG_ZERO: axis = axis * (1 / sqrt(sq))
                              //         else (others stay as they are): if axis.x != 0: axis.x = 1 or -1 (its
                              //            sign); else if axis.z != 0: axis.z = 1 or -1; else axis.y = 1 if
                              //            axis.y >= 0, else -1
                              //      axis = -axis
                              //      angle = acos(d) (__CIacos)
                              //      q2 = S_quat::Make(axis, angle)
                              //
                              //*this = q1 * q2 (S_quat::operator*), copied as s, v.x, v.y, v.z

   S_vector scale;
                              //<inline S_matrix::GetScale> (m)
   {
      float len0, len1, len2;
                              //<inline S_vector::Magnitude> (m row 2)
      {
         float sq = m.m[2][0] * m.m[2][0] + m.m[2][1] * m.m[2][1] + m.m[2][2] * m.m[2][2];
                              //<inline IsMrgZeroLess>
         bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
         if(is_zero)
            len2 = 0.0f;
         else if(fabs(sq - 1.0f) < MRG_ZERO)
            len2 = 1.0f;
         else
            len2 = (float)sqrt(sq);
      }
                              //</inline S_vector::Magnitude>
                              //<inline S_vector::Magnitude> (m row 1)
      {
         float sq = m.m[1][0] * m.m[1][0] + m.m[1][1] * m.m[1][1] + m.m[1][2] * m.m[1][2];
                              //<inline IsMrgZeroLess>
         bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
         if(is_zero)
            len1 = 0.0f;
         else if(fabs(sq - 1.0f) < MRG_ZERO)
            len1 = 1.0f;
         else
            len1 = (float)sqrt(sq);
      }
                              //</inline S_vector::Magnitude>
                              //<inline S_vector::Magnitude> (m row 0)
      {
         float sq = m.m[0][0] * m.m[0][0] + m.m[0][1] * m.m[0][1] + m.m[0][2] * m.m[0][2];
                              //<inline IsMrgZeroLess>
         bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
         if(is_zero)
            len0 = 0.0f;
         else if(fabs(sq - 1.0f) < MRG_ZERO)
            len0 = 1.0f;
         else
            len0 = (float)sqrt(sq);
      }
                              //</inline S_vector::Magnitude>
                              //<inline S_vector::S_vector(float, float, float)>
      scale.x = len0;
      scale.y = len1;
      scale.z = len2;
                              //</inline S_vector::S_vector(float, float, float)>
   }
                              //</inline S_matrix::GetScale>
   if(scale.x + scale.y + scale.z < MRG_ZERO){
                              //<inline S_quat::Identity>
      s = 1.0f;
      v.x = v.y = v.z = 0.0f;
                              //</inline S_quat::Identity>
      return;
   }
   if(scale.x * scale.y * scale.z < MRG_ZERO){
      S_matrix copy = m;
      if(scale.x < MRG_ZERO){
                              //<inline S_vector::Cross> (m row 1 x m row 2)
         copy.m[0][0] = m.m[1][1] * m.m[2][2] - m.m[1][2] * m.m[2][1];
         copy.m[0][1] = m.m[1][2] * m.m[2][0] - m.m[1][0] * m.m[2][2];
         copy.m[0][2] = m.m[1][0] * m.m[2][1] - m.m[1][1] * m.m[2][0];
                              //</inline S_vector::Cross>
                              //<inline S_vector::Magnitude> (copy row 0)
         {
            float sq = copy.m[0][0] * copy.m[0][0] + copy.m[0][1] * copy.m[0][1] + copy.m[0][2] * copy.m[0][2];
                              //<inline IsMrgZeroLess>
            bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
            if(is_zero)
               scale.x = 0.0f;
            else if(fabs(sq - 1.0f) < MRG_ZERO)
               scale.x = 1.0f;
            else
               scale.x = (float)sqrt(sq);
         }
                              //</inline S_vector::Magnitude>
         if(scale.x < MRG_ZERO){
                              //<inline S_vector::S_vector(float, float, float)>
            copy.m[0][0] = 1.0f;
            copy.m[0][1] = 0.0f;
            copy.m[0][2] = 0.0f;
                              //</inline S_vector::S_vector(float, float, float)>
            scale.x = 1.0f;
         }
      }
      if(scale.y < MRG_ZERO){
                              //<inline S_vector::Cross> (m row 0 x m row 2)
         copy.m[1][0] = m.m[0][1] * m.m[2][2] - m.m[0][2] * m.m[2][1];
         copy.m[1][1] = m.m[0][2] * m.m[2][0] - m.m[0][0] * m.m[2][2];
         copy.m[1][2] = m.m[0][0] * m.m[2][1] - m.m[0][1] * m.m[2][0];
                              //</inline S_vector::Cross>
                              //<inline S_vector::Magnitude> (copy row 1)
         {
            float sq = copy.m[1][0] * copy.m[1][0] + copy.m[1][1] * copy.m[1][1] + copy.m[1][2] * copy.m[1][2];
                              //<inline IsMrgZeroLess>
            bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
            if(is_zero)
               scale.y = 0.0f;
            else if(fabs(sq - 1.0f) < MRG_ZERO)
               scale.y = 1.0f;
            else
               scale.y = (float)sqrt(sq);
         }
                              //</inline S_vector::Magnitude>
         if(scale.y < MRG_ZERO){
                              //<inline S_vector::S_vector(float, float, float)>
            copy.m[1][0] = 0.0f;
            copy.m[1][1] = 1.0f;
            copy.m[1][2] = 0.0f;
                              //</inline S_vector::S_vector(float, float, float)>
            scale.y = 1.0f;
         }
      }
      if(scale.z < MRG_ZERO){
                              //<inline S_vector::Cross> (m row 0 x m row 1)
         copy.m[2][0] = m.m[0][1] * m.m[1][2] - m.m[0][2] * m.m[1][1];
         copy.m[2][1] = m.m[0][2] * m.m[1][0] - m.m[0][0] * m.m[1][2];
         copy.m[2][2] = m.m[0][0] * m.m[1][1] - m.m[0][1] * m.m[1][0];
                              //</inline S_vector::Cross>
                              //<inline S_vector::Magnitude> (copy row 2)
         {
            float sq = copy.m[2][0] * copy.m[2][0] + copy.m[2][1] * copy.m[2][1] + copy.m[2][2] * copy.m[2][2];
                              //<inline IsMrgZeroLess>
            bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
            if(is_zero)
               scale.z = 0.0f;
            else if(fabs(sq - 1.0f) < MRG_ZERO)
               scale.z = 1.0f;
            else
               scale.z = (float)sqrt(sq);
         }
                              //</inline S_vector::Magnitude>
         if(scale.z < MRG_ZERO){
                              //<inline S_vector::S_vector(float, float, float)>
            copy.m[2][0] = 0.0f;
            copy.m[2][1] = 0.0f;
            copy.m[2][2] = 1.0f;
                              //</inline S_vector::S_vector(float, float, float)>
            scale.z = 1.0f;
         }
      }
      S_vector copy_scale;
                              //<inline S_matrix::GetScale> (copy)
      {
         float len0, len1, len2;
                              //<inline S_vector::Magnitude> (copy row 2)
         {
            float sq = copy.m[2][0] * copy.m[2][0] + copy.m[2][1] * copy.m[2][1] + copy.m[2][2] * copy.m[2][2];
                              //<inline IsMrgZeroLess>
            bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
            if(is_zero)
               len2 = 0.0f;
            else if(fabs(sq - 1.0f) < MRG_ZERO)
               len2 = 1.0f;
            else
               len2 = (float)sqrt(sq);
         }
                              //</inline S_vector::Magnitude>
                              //<inline S_vector::Magnitude> (copy row 1)
         {
            float sq = copy.m[1][0] * copy.m[1][0] + copy.m[1][1] * copy.m[1][1] + copy.m[1][2] * copy.m[1][2];
                              //<inline IsMrgZeroLess>
            bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
            if(is_zero)
               len1 = 0.0f;
            else if(fabs(sq - 1.0f) < MRG_ZERO)
               len1 = 1.0f;
            else
               len1 = (float)sqrt(sq);
         }
                              //</inline S_vector::Magnitude>
                              //<inline S_vector::Magnitude> (copy row 0)
         {
            float sq = copy.m[0][0] * copy.m[0][0] + copy.m[0][1] * copy.m[0][1] + copy.m[0][2] * copy.m[0][2];
                              //<inline IsMrgZeroLess>
            bool is_zero = (*(int*)&sq < MRG_ZERO_BITMASK);
                              //</inline IsMrgZeroLess>
            if(is_zero)
               len0 = 0.0f;
            else if(fabs(sq - 1.0f) < MRG_ZERO)
               len0 = 1.0f;
            else
               len0 = (float)sqrt(sq);
         }
                              //</inline S_vector::Magnitude>
                              //<inline S_vector::S_vector(float, float, float)>
         copy_scale.x = len0;
         copy_scale.y = len1;
         copy_scale.z = len2;
                              //</inline S_vector::S_vector(float, float, float)>
      }
                              //</inline S_matrix::GetScale>
      if(copy_scale.x * copy_scale.y * copy_scale.z >= MRG_ZERO){
         Make(copy);
      }else{
                              //<inline S_quat::Identity>
         s = 1.0f;
         v.x = v.y = v.z = 0.0f;
                              //</inline S_quat::Identity>
      }
      return;
   }

   float inv_x = 1.0f / scale.x;
   float inv_y = 1.0f / scale.y;
   S_vector right, up, sum;
                              //<inline S_vector::operator *(const float&)> (m row 0)
   right.x = m.m[0][0] * inv_x;
   right.y = m.m[0][1] * inv_x;
   right.z = m.m[0][2] * inv_x;
                              //</inline S_vector::operator *(const float&)>
                              //<inline S_vector::operator *(const float&)> (m row 1)
   up.x = m.m[1][0] * inv_y;
   up.y = m.m[1][1] * inv_y;
   up.z = m.m[1][2] * inv_y;
                              //</inline S_vector::operator *(const float&)>
                              //<inline S_vector::operator +(const S_vector&)>
   sum.x = right.x + up.x;
   sum.y = right.y + up.y;
   sum.z = right.z + up.z;
                              //</inline S_vector::operator +(const S_vector&)>

   S_quat q1;
   if(fabs(up.y) >= 1.0 - MRG_ZERO){
      if(up.y > 0.0f){
                              //<inline S_quat::Identity>
         q1.s = 1.0f;
         q1.v.x = q1.v.y = q1.v.z = 0.0f;
                              //</inline S_quat::Identity>
      }else{
                              //<inline S_quat::S_quat(float, float, float, float)>
         q1.s = 0.0f;
         q1.v.x = 0.0f;
         q1.v.y = 0.0f;
         q1.v.z = 1.0f;
                              //</inline S_quat::S_quat(float, float, float, float)>
      }
   }else{
      S_vector axis;
                              //<inline S_vector::S_vector(float, float, float)>
      axis.x = up.z;
      axis.y = 0.0f;
      axis.z = -up.x;
                              //</inline S_vector::S_vector(float, float, float)>
                              //<inline S_vector::Normalize> (axis.y = 0 folded in)
      float sq = up.z * up.z + up.x * up.x;
      if(fabs(sq - 1.0f) >= MRG_ZERO){
         if(sq >= MRG_ZERO){
                              //<inline S_vector::operator *=(const float&)>
            float f = 1.0f / (float)sqrt(sq);
            axis.x *= f;
            axis.y *= f;
            axis.z *= f;
                              //</inline S_vector::operator *=(const float&)>
         }else{
            if(axis.x != 0.0f)
               axis.x = (axis.x < 0.0f) ? -1.0f : 1.0f;
            else if(axis.z != 0.0f)
               axis.z = (axis.z < 0.0f) ? -1.0f : 1.0f;
            else
               axis.y = 1.0f;
         }
      }
                              //</inline S_vector::Normalize>
                              //<inline S_vector::operator -()>
      axis.x = -axis.x;
      axis.y = -axis.y;
      axis.z = -axis.z;
                              //</inline S_vector::operator -()>
      float angle = (float)acos(up.y);
      q1.Make(axis, angle);
   }

   S_vector sum1;
   if(fabs(q1.s) >= 1.0f){
                              //<inline S_vector::S_vector(float, float, float)>
      sum1.x = 1.0f;
      sum1.y = 1.0f;
      sum1.z = 0.0f;
                              //</inline S_vector::S_vector(float, float, float)>
   }else{
                              //<inline S_quat::RotationMatrix> (only rows 0 + 1, summed)
      float x2 = q1.v.x + q1.v.x;
      float y2 = q1.v.y + q1.v.y;
      float z2 = q1.v.z + q1.v.z;
      sum1.x = (1.0f - (q1.v.y * y2 + q1.v.z * z2)) + (q1.v.x * y2 + q1.s * z2);
      sum1.y = (q1.v.x * y2 - q1.s * z2) + (1.0f - (q1.v.x * x2 + q1.v.z * z2));
      sum1.z = (q1.v.x * z2 + q1.s * y2) + (q1.v.y * z2 - q1.s * x2);
                              //</inline S_quat::RotationMatrix>
   }
   S_vector x1;
                              //<inline S_vector::operator -(const S_vector&)>
   x1.x = sum1.x - up.x;
   x1.y = sum1.y - up.y;
   x1.z = sum1.z - up.z;
                              //</inline S_vector::operator -(const S_vector&)>
                              //<inline S_vector::operator -(const S_vector&)>
   right.x = sum.x - up.x;
   right.y = sum.y - up.y;
   right.z = sum.z - up.z;
                              //</inline S_vector::operator -(const S_vector&)>
                              //<inline S_vector::Dot>
   float d = right.x * x1.x + right.y * x1.y + right.z * x1.z;
                              //</inline S_vector::Dot>

   S_quat q2;
   if(fabs(d) >= 1.0 - MRG_ZERO){
      S_vector cross;
                              //<inline S_vector::Cross> (up x x1)
      cross.x = up.y * x1.z - up.z * x1.y;
      cross.y = up.z * x1.x - up.x * x1.z;
      cross.z = up.x * x1.y - up.y * x1.x;
                              //</inline S_vector::Cross>
                              //<inline S_vector::Dot>
      float t = sum.x * cross.x + sum.y * cross.y + sum.z * cross.z;
                              //</inline S_vector::Dot>
      float angle = (d <= 0.0f) ? PI : 0.0f;
      if(t <= 0.0f){
         q2.Make(up, angle);
      }else{
         S_vector neg_up;
                              //<inline S_vector::operator -()>
         neg_up.x = -up.x;
         neg_up.y = -up.y;
         neg_up.z = -up.z;
                              //</inline S_vector::operator -()>
         q2.Make(neg_up, angle);
      }
   }else{
      S_vector axis;
                              //<inline S_vector::Cross> (x1 x right)
      axis.x = x1.y * right.z - x1.z * right.y;
      axis.y = x1.z * right.x - x1.x * right.z;
      axis.z = x1.x * right.y - x1.y * right.x;
                              //</inline S_vector::Cross>
                              //<inline S_vector::Normalize>
      float sq = axis.x * axis.x + axis.y * axis.y + axis.z * axis.z;
      if(fabs(sq - 1.0f) >= MRG_ZERO){
         if(sq >= MRG_ZERO){
                              //<inline S_vector::operator *=(const float&)>
            float f = 1.0f / (float)sqrt(sq);
            axis.x *= f;
            axis.y *= f;
            axis.z *= f;
                              //</inline S_vector::operator *=(const float&)>
         }else{
            if(axis.x != 0.0f)
               axis.x = (axis.x < 0.0f) ? -1.0f : 1.0f;
            else if(axis.z != 0.0f)
               axis.z = (axis.z < 0.0f) ? -1.0f : 1.0f;
            else
               axis.y = (axis.y >= 0.0f) ? 1.0f : -1.0f;
         }
      }
                              //</inline S_vector::Normalize>
                              //<inline S_vector::operator -()>
      axis.x = -axis.x;
      axis.y = -axis.y;
      axis.z = -axis.z;
                              //</inline S_vector::operator -()>
      float angle = (float)acos(d);
      q2.Make(axis, angle);
   }

   S_quat q;
                              //<inline S_quat::operator *(const S_quat&)> (q1 * q2; with S_vector::Dot,
                              // S_vector::operator *(const float&), S_vector::operator +, S_vector::Cross,
                              // S_quat::S_quat(float, const S_vector&))
   q.s = q1.s * q2.s - (q1.v.x * q2.v.x + q1.v.y * q2.v.y + q1.v.z * q2.v.z);
   q.v.x = (q2.v.x * q1.s + q1.v.x * q2.s) + (q1.v.y * q2.v.z - q1.v.z * q2.v.y);
   q.v.y = (q2.v.y * q1.s + q1.v.y * q2.s) + (q1.v.z * q2.v.x - q1.v.x * q2.v.z);
   q.v.z = (q2.v.z * q1.s + q1.v.z * q2.s) + (q1.v.x * q2.v.y - q1.v.y * q2.v.x);
                              //</inline S_quat::operator *(const S_quat&)>
                              //<inline S_quat::operator=> (implicit)
   s = q.s;
   v.x = q.v.x;
   v.y = q.v.y;
   v.z = q.v.z;
                              //</inline S_quat::operator=>
}

//----------------------------

                              //3x4 matrix multiply, the same hand-written code as S_matrix::operator*
                              // (LS3DF inlines it into S_quat::SetDir)
static inline S_matrix MultMatrix(const S_matrix &m1, const S_matrix &m2){
   S_matrix rtn;
   const S_matrix *m2_ptr = &m2;
   const S_matrix *m1_ptr = &m1;
   S_matrix *rtn_ptr = &rtn;
   __asm{
      mov eax, m1_ptr
      mov ebx, m2_ptr
      mov edi, rtn_ptr
      fld dword ptr [eax+0x00]
      mov dword ptr [edi+0x0c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x00]

      fld dword ptr [eax+0x00]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x04]

      fld dword ptr [eax+0x00]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x04]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x08]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x08]

      fld dword ptr [eax+0x10]
      mov dword ptr [edi+0x1c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x10]

      fld dword ptr [eax+0x10]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x14]

      fld dword ptr [eax+0x10]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x14]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x18]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x18]

      fld dword ptr [eax+0x20]
      mov dword ptr [edi+0x2c], 0
      fmul dword ptr [ebx+0x00]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x20]

      fld dword ptr [eax+0x20]
      fmul dword ptr [ebx+0x04]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x24]

      fld dword ptr [eax+0x20]
      fmul dword ptr [ebx+0x08]
      fld dword ptr [eax+0x24]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x28]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x28]

      fld dword ptr [eax+0x30]
      mov dword ptr [edi+0x3c], 0x3f800000
      fmul dword ptr [ebx+0x00]
      fadd dword ptr [ebx+0x30]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x10]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x20]
      faddp st(1), st
      fstp dword ptr [edi+0x30]

      fld dword ptr [eax+0x30]
      fmul dword ptr [ebx+0x04]
      fadd dword ptr [ebx+0x34]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x14]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x24]
      faddp st(1), st
      fstp dword ptr [edi+0x34]

      fld dword ptr [eax+0x30]
      fmul dword ptr [ebx+0x08]
      fadd dword ptr [ebx+0x38]
      fld dword ptr [eax+0x34]
      fmul dword ptr [ebx+0x18]
      faddp st(1), st
      fld dword ptr [eax+0x38]
      fmul dword ptr [ebx+0x28]
      faddp st(1), st
      fstp dword ptr [edi+0x38]
   }
   return rtn;
}

                              //rotation about z; inline copy of RotateZMatrix
static inline S_matrix RollMatrix(float angle){
   S_matrix matrix = *(S_matrix*)I3D_identity_matrix;
   float cosine = (float)cos(angle);
   float sine = (float)sin(angle);
   matrix.m[0][0] = cosine;
   matrix.m[0][1] = sine;
   matrix.m[1][0] = -sine;
   matrix.m[1][1] = cosine;
   return matrix;
}

// LS3DF 0x1002fb50
void I3DAPI S_quat::SetDir(const S_vector &dir, float roll){
   S_matrix m;
   m.SetDir(dir);
   if(fabs(roll) > MRG_ZERO){
      m = MultMatrix(RollMatrix(roll), m);
   }
   Make(m);
}

//----------------------------

// LS3DF 0x1002fd70
void I3DAPI S_quat::Inverse(S_vector &axis, float &angle) const{
   axis = v;
   axis.Normalize();
   if(s >= 1.0f)
      angle = 0.0f;
   else if(s <= -1.0f)
      angle = PI * 2.0f;
   else
      angle = (float)acos(s) * 2.0f;
}

//----------------------------

// LS3DF 0x1002fee0
S_quat I3DAPI S_quat::Slerp(const S_quat &q, float t, bool shorten) const{
                              //shorten is not used: LS3DF always takes the shorter path
   float cos_a = Dot(q);
                              //q (or -q) as x, y, z, s
   float q1[4];
   if(cos_a < 0.0f){
      cos_a = -cos_a;
      q1[0] = -q.v.x;
      q1[1] = -q.v.y;
      q1[2] = -q.v.z;
      q1[3] = -q.s;
   }else{
      q1[0] = q.v.x;
      q1[1] = q.v.y;
      q1[2] = q.v.z;
      q1[3] = q.s;
   }
   float c0, c1;
   if(1.0f - cos_a > 1e-4){
      float angle = (float)acos(cos_a);
      float sin_a = (float)sin(angle);
      c0 = (float)sin((1.0f - t) * angle) * (1.0f / sin_a);
      c1 = (float)sin(t * angle) * (1.0f / sin_a);
   }else{
                              //very small angle: linear interpolation
      c0 = 1.0f - t;
      c1 = t;
   }
   S_quat ret;
   ret.v.x = v.x * c0 + q1[0] * c1;
   ret.v.y = v.y * c0 + q1[1] * c1;
   ret.v.z = v.z * c0 + q1[2] * c1;
   ret.s = s * c0 + q1[3] * c1;
   return ret;
}

//----------------------------


// LS3DF 0x10030040
S_quat I3DAPI S_quat::RotateByMatrix(const S_matrix &m) const{
   S_quat q;
   q.Make(m);
   return (*this) * q;
}

//----------------------------

// LS3DF 0x10030140
void I3DAPI S_quat::Normalize(){
   float sq = Dot(*this);
   if(sq > MRG_ZERO){
      if(fabs(sq - 1.0f) < MRG_ZERO)
         return;
      float inv_mag = 1.0f / (float)sqrt(sq);
      v.x *= inv_mag;
      v.y *= inv_mag;
      v.z *= inv_mag;
      s *= inv_mag;
      return;
   }
                              //too short: rotation by 180 degrees around the axis of the first non-zero
                              // component (x, z, y)
   if(v.x != 0.0f){
      v.x = (v.x < 0.0f) ? -1.0f : 1.0f;
      s = 0.0f;
   }else if(v.z != 0.0f){
      v.z = (v.z < 0.0f) ? -1.0f : 1.0f;
      s = 0.0f;
   }else{
      v.y = (v.y < 0.0f) ? -1.0f : 1.0f;
      s = 0.0f;
   }
}

//----------------------------

// LS3DF 0x10030290
bool I3DAPI S_plane::IntersectionLine(const S_plane &pl, S_vector &xpt, S_vector &xdir) const{
                              //line direction
   xdir = normal.Cross(pl.normal);
                              //squares of the coordinates of xdir
   S_vector dir2 = xdir * xdir;
   float inv_det;
   if(dir2.z > dir2.y && dir2.z > dir2.x && dir2.z > MRG_ZERO){
                              //point on the XY plane
      inv_det = 1.0f / xdir.z;
      xpt.x = normal.y * pl.d - pl.normal.y * d;
      xpt.y = pl.normal.x * d - normal.x * pl.d;
      xpt.z = 0.0f;
   }else
   if(dir2.y > dir2.x && dir2.y > MRG_ZERO){
                              //point on the XZ plane
      inv_det = 1.0f / xdir.y;
      xpt.x = pl.normal.z * d - normal.z * pl.d;
      xpt.y = 0.0f;
      xpt.z = normal.x * pl.d - pl.normal.x * d;
   }else
   if(dir2.x > MRG_ZERO){
                              //point on the YZ plane
      inv_det = 1.0f / xdir.x;
      xpt.x = 0.0f;
      xpt.y = normal.z * pl.d - pl.normal.z * d;
      xpt.z = pl.normal.y * d - normal.y * pl.d;
   }else
      return false;           //planes are parallel
   xpt *= inv_det;
   xdir *= 1.0f / (float)sqrt(dir2.x + dir2.y + dir2.z);
   return true;
}
//----------------------------

// LS3DF 0x10030440
bool I3DAPI LineLineIntersect(const S_vector &pos1, const S_vector &dir1, const S_vector &pos2, const S_vector &dir2,
   float &t1, float &t2){
                              //closest points of two lines: pos1 + dir1 * t1 and pos2 + dir2 * t2
   S_vector diff = pos1 - pos2;
   float dir2_sq = dir2.Square();
   float dir12 = dir1.Dot(dir2);
   float det = dir1.Square() * dir2_sq - dir12 * dir12;
   if(IsAbsMrgZero(det))
      return false;           //parallel lines
   float diff_dir2 = diff.Dot(dir2);
   t1 = (dir12 * diff_dir2 - diff.Dot(dir1) * dir2_sq) / det;
   t2 = (t1 * dir12 + diff_dir2) / dir2_sq;
   return true;
}