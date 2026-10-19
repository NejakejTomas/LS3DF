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

// LS3DF 0x1002cf20
void I3DAPI S_matrix::Identity(){
   *this = identity_matrix;
}

//----------------------------

// LS3DF 0x1002e360
S_vector S_vector::Cross(const S_vector &v) const{
   return S_vector(y*v.z - z*v.y, z*v.x - x*v.z, x*v.y - y*v.x);
}

//----------------------------

// LS3DF 0x1002e510
S_vector I3DAPI S_matrix::GetScale2() const{
   return S_vector(((const S_vector*)m[0])->Square(), ((const S_vector*)m[1])->Square(),
      ((const S_vector*)m[2])->Square());
}

//----------------------------

// LS3DF 0x1002e710
float I3DAPI S_vector::CosAngleTo(const S_vector &v) const{
                              //no (float) cast on sqrt: the division is done in double (see docs/ghidra.md)
   float cosine = Dot(v) / sqrt(Square() * v.Square());
   return (float)sqrt((cosine + 1.0f) * 0.5f);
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

// LS3DF 0x1002f9f0
float S_vector::Magnitude() const{
   float sq = Square();
   if(IsMrgZeroLess(sq))
      return 0.0f;
   if(fabs(sq - 1.0f) < MRG_ZERO)
      return 1.0f;
   return (float)sqrt(sq);
}
