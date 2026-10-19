#include "I3d_math.h"
#include <stdlib.h>

                              //no public name in LS3D: file-local
static const S_matrix identity_matrix = {
   1.0f, 0.0f, 0.0f, 0.0f,
   0.0f, 1.0f, 0.0f, 0.0f,
   0.0f, 0.0f, 1.0f, 0.0f,
   0.0f, 0.0f, 0.0f, 1.0f,
};

//----------------------------

// LS3DF 0x1002cda0
float __cdecl RandFloat(){
   return (float)rand() * (1.0f / RAND_MAX);
}

//----------------------------

// LS3DF 0x1002cdc0
S_matrix I3DAPI RotateXMatrix(float angle){
   S_matrix matrix = identity_matrix;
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
   S_matrix matrix = identity_matrix;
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
   S_matrix matrix = identity_matrix;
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
   *this = identity_matrix;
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

//not 100%: in m[3][1], m[3][2] LS3DF multiplies/adds in another operand order (18 bytes)
// LS3DF 0x1002d0b0
bool I3DAPI S_matrix::Inverse(const S_matrix &m1){
                              //first column of the adjugate of the 3x3 part
   m[0][0] = m1.m[1][1] * m1.m[2][2] - m1.m[2][1] * m1.m[1][2];
   m[1][0] = m1.m[2][2] * m1.m[1][0] - m1.m[2][0] * m1.m[1][2];
   m[2][0] = m1.m[2][1] * m1.m[1][0] - m1.m[1][1] * m1.m[2][0];
   float det = m1.m[0][0] * m[0][0] - m[1][0] * m1.m[0][1] + m[2][0] * m1.m[0][2];
   if(fabs(det) < MRG_ZERO){
      *this = identity_matrix;
      return false;
   }
   float inv_det = 1.0f / det;
   m[0][0] *= inv_det;
   m[0][1] = -((m1.m[2][2] * m1.m[0][1] - m1.m[2][1] * m1.m[0][2]) * inv_det);
   m[0][2] = (m1.m[1][2] * m1.m[0][1] - m1.m[0][2] * m1.m[1][1]) * inv_det;
   m[0][3] = 0.0f;
   m[1][0] = -(inv_det * m[1][0]);
   m[1][1] = (m1.m[0][0] * m1.m[2][2] - m1.m[0][2] * m1.m[2][0]) * inv_det;
   m[1][2] = -((m1.m[0][0] * m1.m[1][2] - m1.m[0][2] * m1.m[1][0]) * inv_det);
   m[1][3] = 0.0f;
   m[2][0] *= inv_det;
   m[2][1] = -((m1.m[2][1] * m1.m[0][0] - m1.m[2][0] * m1.m[0][1]) * inv_det);
   m[2][2] = (m1.m[1][1] * m1.m[0][0] - m1.m[1][0] * m1.m[0][1]) * inv_det;
   m[2][3] = 0.0f;
                              //translation: -(position rotated by the inverse)
   m[3][0] = -(m[0][0] * m1.m[3][0] + m[2][0] * m1.m[3][2] + m[1][0] * m1.m[3][1]);
   m[3][1] = -(m1.m[3][0] * m[0][1] + (m1.m[3][2] * m[2][1] + m[1][1] * m1.m[3][1]));
   m[3][2] = -(m1.m[3][2] * m[2][2] + (m[1][2] * m1.m[3][1] + m1.m[3][0] * m[0][2]));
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
   *this = identity_matrix;
   S_vector &right = (S_vector&)m[0];
   ((S_vector&)m[2]).SetNormalized(dir);
                              //right vector in the xz plane, perpendicular to dir
   float sq = dir.z * dir.z + dir.x * dir.x;
   if(sq > MRG_ZERO){
      if(fabs(sq - 1.0f) < MRG_ZERO){
         right.x = dir.z;
         right.z = -dir.x;
      }else{
         float inv_mag = 1.0f / (float)sqrt(sq);
         right.x = inv_mag * dir.z;
         right.z = -(inv_mag * dir.x);
      }
   }
   if(fabs(dir.z) + fabs(dir.x) > MRG_ZERO)
      right.SetNormalized(S_vector(dir.z, 0.0f, -dir.x));
                              //up = -(right x dir); written with m[0] (the "right" reference gives another
                              // operand order)
   S_vector cross(m[0][1] * dir.z - m[0][2] * dir.y, m[0][2] * dir.x - dir.z * m[0][0],
      dir.y * m[0][0] - m[0][1] * dir.x);
   (S_vector&)m[1] = S_vector(-cross.x, -cross.y, -cross.z);
}

//----------------------------

                              //not 100%: the products of the first Dot and of the first Square are in
                              // another order (12 bytes). The out-of-line calls of the S_vector constructor,
                              // Dot, SetNormalized and Cross come from VC6's inline budget.
// LS3DF 0x1002dcf0
void I3DAPI S_matrix::SetDir3(const S_vector &dir, const S_vector &up){
   S_vector &z_axis = (S_vector&)m[2];
   z_axis.SetNormalized(dir);
                              //up without its part along dir
   S_vector up_dir = up - z_axis * z_axis.Dot(up);
   if(up_dir.Square() < MRG_ZERO){
                              //up parallel to dir: try the z axis, then the y axis
      up_dir = S_vector(0.0f, 0.0f, 1.0f) - z_axis * m[2][2];
      if(up_dir.Square() < MRG_ZERO){
         up_dir = S_vector(0.0f, 1.0f, 0.0f) - z_axis * m[2][1];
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
      (S_vector&)m[0] = (const S_vector&)identity_matrix.m[0];
      (S_vector&)m[1] = (const S_vector&)identity_matrix.m[1];
      (S_vector&)m[2] = (const S_vector&)identity_matrix.m[2];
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
      rtn = identity_matrix;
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

                              //not 100%: 'this' and the v pointer are in swapped registers (edx/ecx), so the
                              // zero branch writes v.x through the other register (19 bytes)
// LS3DF 0x1002ee00
void I3DAPI S_quat::Make(const S_vector &axis, float angle){
   float half_angle = angle * 0.5f;
   s = (float)cos(half_angle);
   v = axis * (float)sin(half_angle);
                              //normalize
   float sq = Dot(*this);
   if(fabs(sq - 1.0f) < MRG_ZERO)
      return;
   if(sq < MRG_ZERO){
      v.x = 0.0f;
      v.y = 0.0f;
      v.z = 0.0f;
      s = 1.0f;
      return;
   }
   float inv_mag = 1.0f / (float)sqrt(sq);
   v *= inv_mag;
   s *= inv_mag;
}

//----------------------------


                              //vector (1, 1, 0) rotated by q (sum of the right and up rows of q's matrix)
static inline S_vector RotateRightUp(const S_quat &q){
   if(fabs(q.s) >= 1.0f)
      return S_vector(1.0f, 1.0f, 0.0f);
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
   return S_vector(1.0f - (yy + zz) + (xy + wz), (xy - wz) + (1.0f - (xx + zz)), (xz + wy) + (yz - wx));
}

                              //not 100%: the out-of-line calls in the scale part (GetScale's Magnitude and
                              // constructor) and the repair part (Cross's constructor) match now, but the
                              // main part is built differently: LS3DF inlines everything there except the
                              // final q1 * q2, our build runs out of inline budget (see docs/matching.md)
// LS3DF 0x1002eef0
void I3DAPI S_quat::Make(const S_matrix &m){
   const S_vector &right = (const S_vector&)m.m[0];
   const S_vector &up = (const S_vector&)m.m[1];
   const S_vector &dir = (const S_vector&)m.m[2];
   S_vector scale = m.GetScale();
   if(!(scale.x + scale.y + scale.z < MRG_ZERO)){
      if(scale.x * scale.y * scale.z < MRG_ZERO){
                              //a zero row: rebuild it from the other two, then try again
         S_matrix fixed = m;
         S_vector &fixed_right = (S_vector&)fixed.m[0];
         S_vector &fixed_up = (S_vector&)fixed.m[1];
         S_vector &fixed_dir = (S_vector&)fixed.m[2];
         if(scale.x < MRG_ZERO){
            fixed_right = up.Cross(dir);
            scale.x = fixed_right.Magnitude();
            if(scale.x < MRG_ZERO){
               fixed_right = S_vector(1.0f, 0.0f, 0.0f);
               scale.x = 1.0f;
            }
         }
         if(scale.y < MRG_ZERO){
            fixed_up = right.Cross(dir);
            scale.y = fixed_up.Magnitude();
            if(scale.y < MRG_ZERO){
               fixed_up = S_vector(0.0f, 1.0f, 0.0f);
               scale.y = 1.0f;
            }
         }
         if(scale.z < MRG_ZERO){
            fixed_dir = right.Cross(up);
            scale.z = fixed_dir.Magnitude();
            if(scale.z < MRG_ZERO){
               fixed_dir = S_vector(0.0f, 0.0f, 1.0f);
               scale.z = 1.0f;
            }
         }
         S_vector fixed_scale = fixed.GetScale();
         if(fixed_scale.x * fixed_scale.y * fixed_scale.z >= MRG_ZERO){
            S_quat q;
            q.Make(fixed);
            v = q.v;
            s = q.s;
            return;
         }
      }else{
         float inv_scale_x = 1.0f / scale.x;
         float inv_scale_y = 1.0f / scale.y;
         S_vector norm_up = up * inv_scale_y;
         S_vector norm_right_up = norm_up + right * inv_scale_x;
                              //q1: rotate the y axis to up
         S_quat q1;
         if(fabs(norm_up.y) >= 1.0 - MRG_ZERO){
            if(norm_up.y > 0.0f)
               q1 = S_quat(1.0f, S_vector(0.0f, 0.0f, 0.0f));
            else
               q1 = S_quat(0.0f, S_vector(0.0f, 0.0f, 1.0f));
         }else{
            S_vector axis;
            axis.SetNormalized(S_vector(norm_up.z, 0.0f, -norm_up.x));
            q1.Make(S_vector(-axis.x, -axis.y, -axis.z), (float)acos(norm_up.y));
         }
                              //q2: rotate around up so that right matches
         S_vector q1_right = RotateRightUp(q1) - norm_up;
         S_vector m_right = norm_right_up - norm_up;
         float cos_angle = q1_right.Dot(m_right);
         S_quat q2;
         if(fabs(cos_angle) >= 1.0 - MRG_ZERO){
            float side = m_right.Dot(S_vector(norm_up.y * q1_right.z - norm_up.z * q1_right.y,
               norm_up.z * q1_right.x - norm_up.x * q1_right.z,
               norm_up.x * q1_right.y - norm_up.y * q1_right.x));
            float angle = (cos_angle > 0.0f) ? 0.0f : PI;
            if(side > 0.0f)
               q2.Make(S_vector(-norm_up.x, -norm_up.y, -norm_up.z), angle);
            else
               q2.Make(norm_up, angle);
         }else{
            S_vector axis;
            axis.SetNormalized(S_vector(q1_right.y * m_right.z - q1_right.z * m_right.y,
               q1_right.z * m_right.x - q1_right.x * m_right.z,
               q1_right.x * m_right.y - q1_right.y * m_right.x));
            q2.Make(S_vector(-axis.x, -axis.y, -axis.z), (float)acos(cos_angle));
         }
         *this = q1 * q2;
         return;
      }
   }
   s = 1.0f;
   v.z = 0.0f;
   v.y = 0.0f;
   v.x = 0.0f;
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
   S_matrix matrix = identity_matrix;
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

                              //normalize v in place; a too short v gives an axis by the sign of its first
                              // non-zero component (x, z, y)
static inline void NormalizeVector(S_vector &v){
   float sq = v.Square();
   if(fabs(sq - 1.0f) < MRG_ZERO)
      return;
   if(sq < MRG_ZERO){
      if(v.x != 0.0f)
         v.x = (v.x < 0.0f) ? -1.0f : 1.0f;
      else if(v.z != 0.0f)
         v.z = (v.z < 0.0f) ? -1.0f : 1.0f;
      else
         v.y = (v.y < 0.0f) ? -1.0f : 1.0f;
      return;
   }
   float inv_mag = 1.0f / (float)sqrt(sq);
   v.x = inv_mag * v.x;
   v.y = inv_mag * v.y;
   v.z = inv_mag * v.z;
}

// LS3DF 0x1002fd70
void I3DAPI S_quat::Inverse(S_vector &axis, float &angle) const{
   axis = v;
   NormalizeVector(axis);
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

                              //not 100%: in the first coordinate of the cross product LS3DF loads pn.y
                              // first, we load normal.z first (4 bytes)
// LS3DF 0x10030290
bool I3DAPI S_plane::IntersectionLine(const S_plane &pl, S_vector &xpt, S_vector &xdir) const{
                              //the reference gives LS3DF's operand order in the products with pl.normal
   const S_vector &pn = pl.normal;
                              //line direction
   xdir = normal.Cross(pn);
                              //squares of the coordinates of xdir
   S_vector dir2(xdir.x * xdir.x, xdir.y * xdir.y, xdir.z * xdir.z);
   float inv_det;
   if(dir2.z > dir2.y && dir2.z > dir2.x && dir2.z > MRG_ZERO){
                              //point on the XY plane
      inv_det = 1.0f / xdir.z;
      xpt.x = normal.y * pl.d - pn.y * d;
      xpt.y = pn.x * d - normal.x * pl.d;
      xpt.z = 0.0f;
   }else
   if(dir2.y > dir2.x && dir2.y > MRG_ZERO){
                              //point on the XZ plane
      inv_det = 1.0f / xdir.y;
      xpt.x = pn.z * d - normal.z * pl.d;
      xpt.y = 0.0f;
      xpt.z = normal.x * pl.d - pn.x * d;
   }else
   if(dir2.x > MRG_ZERO){
                              //point on the YZ plane
      inv_det = 1.0f / xdir.x;
      xpt.x = 0.0f;
      xpt.y = normal.z * pl.d - pn.z * d;
      xpt.z = pn.y * d - normal.y * pl.d;
   }else
      return false;           //planes are parallel
   xpt.x *= inv_det;
   xpt.y *= inv_det;
   xpt.z *= inv_det;
   float inv_mag = 1.0f / (float)sqrt(dir2.x + dir2.y + dir2.z);
   xdir.x *= inv_mag;
   xdir.y *= inv_mag;
   xdir.z *= inv_mag;
   return true;
}
