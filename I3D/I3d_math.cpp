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

//not 100%: LS3DF keeps cos(half_angle) on the FPU stack for s*s, we spill it; register roles differ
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
   v.x *= inv_mag;
   v.y *= inv_mag;
   v.z *= inv_mag;
   s *= inv_mag;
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

//----------------------------

                              //cross product b x a; the argument order (and inline helpers at all) give
                              // LS3DF's operand order in S_quat::operator*
static inline S_vector CrossBA(const S_vector &a, const S_vector &b){
   return S_vector(b.y * a.z - b.z * a.y, b.z * a.x - b.x * a.z, b.x * a.y - b.y * a.x);
}

                              //not 100%: two products load their operands swapped (last product of the
                              // cross product and two in the dot product, 8 bytes)
// LS3DF 0x1002fa70
S_quat S_quat::operator *(const S_quat &q) const{
   S_vector cross = CrossBA(q.v, v);
   S_vector sum = q.v * s + v * q.s;
   return S_quat(q.s * s - q.v.Dot(v), sum + cross);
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
