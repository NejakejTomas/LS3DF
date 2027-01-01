// Engine math types (LS3DF.dll, game 1.2).
// Layouts are verified in LS3DF (byte-identical functions, constructor/field accesses).
// Method signatures and calling conventions come from the LS3D mangled names.
// Names follow Insanity3D's I3d_math.h (same engine family) where LS3D gives no names; macro names are guesses.
// GHIDRA_TYPES: defined when Ghidra parses this file (tools/ghidra/SyncHeaderTypes.java); hides everything
// except the data layout.

#ifndef __I3D_MATH_H
#define __I3D_MATH_H

#ifndef GHIDRA_TYPES

#include <math.h>
#include <string.h>

#define I3DAPI __stdcall
#ifdef LS3D_EXPORTS           //defined by the build of the DLL (name ours)
#define I3D_EXPORT __declspec(dllexport)
#else
#define I3D_EXPORT
#endif

#define PI 3.14159265358979323846f
#define MRG_ZERO 1e-8f
#define MRG_ZERO_BITMASK 0x322bcc77

#pragma warning(disable:4035)
                              //true if f < MRG_ZERO, compared as integer bits (LS3DF: S_vector::AngleTo)
inline bool IsMrgZeroLess(float f){
   __asm{
      xor eax, eax
      cmp f, MRG_ZERO_BITMASK
      setl al
   }
}
                              //true if |f| < MRG_ZERO, compared as integer bits (LS3DF: ISND_sound::SetPanning)
                              //__asm: LS3D/LS3DF have this hand-written code (push/pop temp, xor before cmp);
                              //C++ versions don't produce it (Insanity3D has it as inline asm too)
inline bool IsAbsMrgZero(float f){
   __asm{
      fld f
      push eax
      fabs
      fstp dword ptr [esp]
      pop edx
      xor eax, eax
      cmp edx, MRG_ZERO_BITMASK
      setl al
   }
}
#pragma warning(default:4035)
                              //the bits of i as float (Insanity3D's I3D2.h)
inline float I3DIntAsFloat(int i){ return *(float*)&i; }
                              //round to the nearest integer (FPU rounding mode)
                              //__asm: same code as Insanity3D's FloatToInt (fld, fistp into the parameter);
                              // __forceinline: LS3DF inlines it past VC6's size limit (docs/codegen.md)
__forceinline int FloatToInt(float f){
   __asm{
      fld f
      fistp f
   }
   return *(int*)&f;
}

#endif   //!GHIDRA_TYPES

struct S_matrix;
struct S_quat;
struct S_plane;

//----------------------------
                              //2D vector
struct S_vector2{
   float x, y;
#ifndef GHIDRA_TYPES
                              //constructors from Insanity3D (the empty one gives no constructor loop for 'new
                              // S_vector2[n]'; they change I3D_lit_object::Construct's inline weight)
   inline S_vector2(){}
   inline S_vector2(float x1, float y1): x(x1), y(y1){}
// LS3DF 0x100268c0
   inline float Magnitude() const{ return (float)sqrt(x*x + y*y); }
// LS3DF 0x100268e0
   inline float Dot(const S_vector2 &v) const{ return x*v.x + y*v.y; }
   inline float Square() const;
   inline S_vector2 operator -(const S_vector2 &v) const{ return S_vector2(x - v.x, y - v.y); }
   inline S_vector2 operator +(const S_vector2 &v) const;
   inline S_vector2 &operator +=(const S_vector2 &v);
   inline S_vector2 operator *(const S_vector2 &v) const;
   inline S_vector2 operator *(float f) const;
   inline S_vector2 &operator *=(float f);
   inline S_vector2 operator /(float f) const;
   inline S_vector2 &operator /=(float f){
      x /= f, y /= f;
      return *this;
   }
                              //normalize; a too short vector stays as it is (Insanity3D's operator /=; the
                              // test is LS3DF's: m > MRG_ZERO)
   inline void Normalize(){
      float m = Magnitude();
      if(m > MRG_ZERO)
         operator /=(m);
   }
                              //signed distance to the line through p in direction dir (> 0: right side)
   inline float DistanceToLine(const S_vector2 &p, const S_vector2 &dir) const{
      S_vector2 n(-dir.y, dir.x);
      n.Normalize();
      return Dot(n) - p.Dot(n);
   }
   inline bool GetIntersection(const S_vector2 &p1, const S_vector2 &d1, const S_vector2 &p2, const S_vector2 &d2);
   I3D_EXPORT float I3DAPI AngleTo(const S_vector2&) const;
#endif
};

//----------------------------
                              //3D vector
struct S_vector{
   float x, y, z;
#ifndef GHIDRA_TYPES
                              //out-of-line copy: EnvProcess calls it (no inlining in a function with __asm)
// LS3DF 0x1004e960
   S_vector(){}
// LS3DF 0x1000dd60
   S_vector(float x1, float y1, float z1): x(x1), y(y1), z(z1){}
// LS3DF 0x100112a0
   S_vector operator *(const float &f) const{ return S_vector(x * f, y * f, z * f); }
// LS3DF 0x10056e60
   inline S_vector &operator *=(const float &f){
      x *= f;
      y *= f;
      z *= f;
      return *this;
   }
   inline S_vector operator -() const{ return S_vector(-x, -y, -z); }
                              //from Insanity3D (there: f[i], our struct has no array member)
   inline float &operator [](int i){ return (&x)[i]; }
   inline const float &operator [](int i) const{ return (&x)[i]; }
                              //from Insanity3D
   inline S_vector operator /(float f) const{
      f = 1.0f / f;
      return S_vector(x * f, y * f, z * f);
   }
                              //Insanity3D's form (f reused); LS3D: out-of-line copy in T&l.obj
   inline S_vector &operator /=(float f){
      f = 1.0f / f;
      x *= f, y *= f, z *= f;
      return *this;
   }

// LS3DF 0x100112d0
   S_vector operator +(const S_vector &v) const{ return S_vector(x + v.x, y + v.y, z + v.z); }
                              //LS3D: out-of-line copy in T&l.obj
   inline S_vector &operator +=(const S_vector &v){
      x += v.x;
      y += v.y;
      z += v.z;
      return *this;
   }
   inline S_vector &operator -=(const S_vector &v);
// LS3DF 0x1000dd80
   S_vector operator -(const S_vector &v) const{ return S_vector(x - v.x, y - v.y, z - v.z); }
                              //component-wise product (LS3D: out-of-line copy in T&l.obj)
   inline S_vector operator *(const S_vector &v) const{ return S_vector(x * v.x, y * v.y, z * v.z); }
   inline S_vector &operator *=(const S_vector &v);

                              //name from Insanity3D
   inline void Zero(){ x = 0.0f, y = 0.0f, z = 0.0f; }
// LS3DF 0x1000ddb0
   inline float Dot(const S_vector &v) const{ return x*v.x + y*v.y + z*v.z; }
                              //signed distance to the plane (Insanity3D)
   inline float DistanceToPlane(const S_vector &p, const S_vector &n) const;
   inline float DistanceToPlane(const struct S_plane&) const;
   inline float DistanceToLine(const S_vector &p, const S_vector &dir) const;
   inline bool operator ==(const S_vector &v) const;
   inline bool operator !=(const S_vector &v) const;
   inline float Square() const{ return x*x + y*y + z*z; }
   inline bool IsNull() const;
   inline float Sum() const{ return x+y+z; }
                              //brightness of a color (name from Insanity3D)
   inline float GetBrightness() const{ return x*.3f + y*.6f + z*.1f; }
                              //the square written out, not Square() (Insanity3D's form): LS3D/LS3DF have no
                              // out-of-line Square anywhere, our build called it from Magnitude in
                              // m_PrepareDummyStruct and S_quat::Make; a guess, see docs/todo-after-matching.md
// LS3DF 0x1002f9f0
   inline float Magnitude() const{
      float sq = x*x + y*y + z*z;
      if(IsMrgZeroLess(sq))
         return 0.0f;
      if(fabs(sq - 1.0f) < MRG_ZERO)
         return 1.0f;
      return (float)sqrt(sq);
   }
// LS3DF 0x10012500
   inline float Magnitude2() const{ return x*x + y*y + z*z; }
                              //set to the normal of triangle a, b, c (not normalized)
// LS3DF 0x1000ddd0
   inline void GetNormal(const S_vector &a, const S_vector &b, const S_vector &c){
      S_vector v = c - b;
      S_vector u = a - b;
      x = v.y * u.z - v.z * u.y;
      y = v.z * u.x - v.x * u.z;
      z = v.x * u.y - v.y * u.x;
   }
                              //set to normalized v; a too short v gives an axis by the sign of its first
                              // non-zero component (x, z, y)
// LS3DF 0x10014970
   inline void SetNormalized(const S_vector &v){
      x = v.x;
      y = v.y;
      z = v.z;
      float sq = v.z * v.z + v.y * v.y + v.x * v.x;
      if(fabs(sq - 1.0f) < MRG_ZERO){
         x = v.x;
         y = v.y;
         z = v.z;
         return;
      }
      if(sq < MRG_ZERO){
         if(v.x != 0.0f)
            x = (v.x < 0.0f) ? -1.0f : 1.0f;
         else if(v.z != 0.0f)
            z = (v.z < 0.0f) ? -1.0f : 1.0f;
         else
            y = (v.y < 0.0f) ? -1.0f : 1.0f;
         return;
      }
                              //sq reused for 1 / length (LS3DF: one stack slot, products from memory)
      sq = 1.0f / (float)sqrt(sq);
      x = sq * v.x;
      y = sq * v.y;
      z = sq * v.z;
   }

                              //normalize; a too short vector becomes an axis by the sign of its first
                              // non-zero component (x, z, y); __forceinline and the square written out: LS3DF
                              // inlines both past VC6's size limit (docs/codegen.md)
   __forceinline void Normalize(){
      float sq = x*x + y*y + z*z;
      if(fabs(sq - 1.0f) < MRG_ZERO)
         return;
      if(sq < MRG_ZERO){
         if(x)
            x = (x < 0.0f) ? -1.0f : 1.0f;
         else if(z)
            z = (z < 0.0f) ? -1.0f : 1.0f;
         else
            y = (y < 0.0f) ? -1.0f : 1.0f;
         return;
      }
                              //sq is 1 / length from here; the local 'one' is a guess (todo): the callers' operand
                              // orders need one more symbol here
      float one = 1.0f;
      sq = one / (float)sqrt(sq);
      x *= sq;
      y *= sq;
      z *= sq;
   }

                              //the same as Normalize, for plane normals (name ours): LS3DF stores the axis
                              // values there with mov (if/else), elsewhere with fld/fstp (Normalize's
                              // ternaries); __forceinline as Normalize (docs/codegen.md, user 2026-11-02)
   __forceinline void NormalizeNormal(){
      float sq = x*x + y*y + z*z;
      if(fabs(sq - 1.0f) < MRG_ZERO)
         return;
      if(sq < MRG_ZERO){
         if(x != 0.0f){
            if(x < 0.0f) x = -1.0f; else x = 1.0f;
         }else if(z != 0.0f){
            if(z < 0.0f) z = -1.0f; else z = 1.0f;
         }else{
            if(y < 0.0f) y = -1.0f; else y = 1.0f;
         }
         return;
      }
      sq = 1.0f / (float)sqrt(sq);
      x = sq * x;
      y = sq * y;
      z = sq * z;
   }
                              //normalize, then scale to length len (name ours)
   inline void SetLength(const float &len){
      Normalize();
      x *= len;
      y *= len;
      z *= len;
   }
   inline S_vector Cross(const S_vector &v) const;
   I3D_EXPORT S_vector I3DAPI operator *(const S_matrix&) const;
   I3D_EXPORT S_vector &I3DAPI operator *=(const S_matrix&);
   I3D_EXPORT S_vector I3DAPI RotateByMatrix(const S_matrix&) const;
   I3D_EXPORT S_vector I3DAPI RotateByNormMatrix(const S_matrix&) const;
   I3D_EXPORT float I3DAPI AngleTo(const S_vector&) const;
   I3D_EXPORT float I3DAPI CosAngleTo(const S_vector&) const;
#endif
};

//----------------------------
                              //vector with w (LS3D name; Insanity3D: S_vectorw)
struct S_vector4: public S_vector{
   float w;
#ifndef GHIDRA_TYPES
   S_vector4(){}
                              //w in the initializer list: LS3DF stores w first (GlobalAmbientEmissive)
   S_vector4(float x1, float y1, float z1, float w1): w(w1){ x = x1; y = y1; z = z1; }
#endif
};

#ifndef GHIDRA_TYPES
                              //defined here, after S_vector4: the place of its copy in I3d_math.obj (after
                              // S_matrix::SetRot) needs this much header code before it
// LS3DF 0x1002e360
inline S_vector S_vector::Cross(const S_vector &v) const{
   return S_vector(y*v.z - z*v.y, z*v.x - x*v.z, x*v.y - y*v.x);
}
#endif

//----------------------------
                              //4x4 matrix, rows: 0 = right, 1 = up, 2 = direction, 3 = position
struct S_matrix{
   float m[4][4];
#ifndef GHIDRA_TYPES
                              //user-declared (as Insanity3D's): VC6 then builds a returned matrix directly in
                              // its destination, without a copy (docs/codegen.md)
   S_matrix(){}
   S_matrix &Make(const S_matrix&, const S_matrix&);
   S_matrix &Make4X4(const S_matrix&, const S_matrix&);
   inline float &operator()(int y, int x){ return m[y][x]; }
   inline const float &operator()(int y, int x) const{ return m[y][x]; }
                              //row as a vector (Insanity3D)
   inline const S_vector &operator()(int y) const{ return *(const S_vector*)m[y]; }
   inline S_vector &operator()(int y){ return *(S_vector*)m[y]; }
   inline void Zero();

   I3D_EXPORT void I3DAPI Identity();
   I3D_EXPORT bool I3DAPI Inverse(const S_matrix&);
                              //Insanity3D's name; inline here: its copy takes one stack slot for all calls
   inline bool I3DAPI Invert(){ return Inverse(S_matrix(*this)); }
                              //inverse matrix (Insanity3D's operator; LS3D has only Inverse, so the copy
                              // is inverted from a temporary)
   inline S_matrix operator ~() const{
      S_matrix rtn = *this;
      rtn.Inverse(S_matrix(*this));
      return rtn;
   }
   I3D_EXPORT S_matrix I3DAPI operator *(const S_matrix&) const;
   I3D_EXPORT S_matrix &I3DAPI operator *=(const S_matrix&);
   I3D_EXPORT S_matrix I3DAPI Mult4X4(const S_matrix&) const;
   I3D_EXPORT S_matrix I3DAPI RotateByMatrix(const S_matrix&) const;
   I3D_EXPORT void I3DAPI SetDir(const S_vector &dir);
   I3D_EXPORT void I3DAPI SetDir(const S_vector &dir, const S_vector &up);
   I3D_EXPORT void I3DAPI SetDir3(const S_vector &dir, const S_vector &up);
   I3D_EXPORT void I3DAPI SetRot(const S_quat&);
   I3D_EXPORT void I3DAPI SetRot(const S_matrix&);
   I3D_EXPORT void I3DAPI SetRot3(const S_quat&);
   I3D_EXPORT S_vector I3DAPI GetScale() const;
   I3D_EXPORT S_vector I3DAPI GetScale2() const;
   I3D_EXPORT float I3DAPI GetUScale() const;
#endif
};

#ifndef GHIDRA_TYPES
                              //identity matrix, used as *(S_matrix*)I3D_identity_matrix (Insanity3D's name and
                              // type); a static in the header, so every object has its own copy (LS3DF: 58,
                              // 0x1009bf48 in I3d_math.obj, ...); no I3DGetIdentityMatrix() in LS3D/LS3DF
static const float I3D_identity_matrix[] = {
   1.0f, 0.0f, 0.0f, 0.0f,
   0.0f, 1.0f, 0.0f, 0.0f,
   0.0f, 0.0f, 1.0f, 0.0f,
   0.0f, 0.0f, 0.0f, 1.0f,
};

//----------------------------
// Identity matrix (Insanity3D's name; not called). The reference to I3D_identity_matrix keeps the array in every
// object (LS3DF: 58 copies; VC6 drops an unreferenced static const).
inline const S_matrix &I3DGetIdentityMatrix(){ return *(S_matrix*)I3D_identity_matrix; }
#endif

//----------------------------
                              //quaternion, scalar part first
struct S_quat{
   float s;
   S_vector v;
#ifndef GHIDRA_TYPES
   S_quat(){}
   S_quat(float s1, const S_vector &v1): s(s1), v(v1){}
                              //from Insanity3D
   S_quat(float s1, float x1, float y1, float z1): s(s1){
      v.x = x1, v.y = y1, v.z = z1;
   }
                              //no rotation (Insanity3D name; its v.Zero() stores x first, LS3DF z first)
   inline void Identity(){ s = 1.0f; v.x = v.y = v.z = 0.0f; }

   inline float Dot(const S_quat q) const{ return s*q.s + v.x*q.v.x + v.y*q.v.y + v.z*q.v.z; }
// LS3DF 0x1002fa70
   inline S_quat operator *(const S_quat &q) const{
      return S_quat(s * q.s - v.Dot(q.v), q.v * s + v * q.s + v.Cross(q.v));
   }
   inline S_quat operator +(const S_quat &q) const;
   inline S_quat operator -(const S_quat &q) const;
   inline S_quat &operator *=(const S_quat &q);
   inline S_quat operator *(float f) const;

   I3D_EXPORT void I3DAPI Make(const S_vector &axis, float angle);
   I3D_EXPORT void I3DAPI Make(const S_matrix&);
   I3D_EXPORT S_matrix I3DAPI RotationMatrix() const;
   I3D_EXPORT S_vector I3DAPI GetDir() const;
   I3D_EXPORT void I3DAPI SetDir(const S_vector &dir, float roll);
   I3D_EXPORT void I3DAPI Inverse(S_vector &axis, float &angle) const;
   I3D_EXPORT S_quat I3DAPI Slerp(const S_quat&, float, bool) const;
   I3D_EXPORT S_quat I3DAPI RotateByMatrix(const S_matrix&) const;
   I3D_EXPORT void I3DAPI Normalize();
#endif
};

//----------------------------
                              //plane: normal.Dot(p) + d = 0
struct S_plane{
   S_vector normal;
   float d;
#ifndef GHIDRA_TYPES
                              //constructors from Insanity3D
   S_plane(){}
   S_plane(const S_vector &n, float d1): normal(n), d(d1){}
   S_plane(float x, float y, float z, float d1): normal(x, y, z), d(d1){}
                              //plane of the triangle v0, v1, v2; Insanity3D calls ComputePlane here, LS3DF
                              // inlines Dot here (I3D_sector::UpdateCHPlanesW), one inline level less
   S_plane(const S_vector &v0, const S_vector &v1, const S_vector &v2){
      normal.GetNormal(v0, v1, v2);
      normal.NormalizeNormal();
      d = -normal.Dot(v0);
   }

   I3D_EXPORT bool I3DAPI IntersectionLine(const S_plane&, S_vector &xpt, S_vector &xdir) const;
                              //ret = where the line pos + u * dir crosses the plane; false: parallel, ret not set
                              // (name from Insanity3D)
   inline bool Intersection(const S_vector &pos, const S_vector &dir, S_vector &ret) const;
#endif
};

#ifndef GHIDRA_TYPES
inline float S_vector::DistanceToPlane(const S_plane &pl) const{
   return x*pl.normal.x + y*pl.normal.y + z*pl.normal.z + pl.d;
}

I3D_EXPORT S_matrix I3DAPI RotateXMatrix(float angle);
I3D_EXPORT S_matrix I3DAPI RotateYMatrix(float angle);
I3D_EXPORT S_matrix I3DAPI RotateZMatrix(float angle);
I3D_EXPORT bool I3DAPI LineLineIntersect(const S_vector&, const S_vector&, const S_vector&, const S_vector&,
   float&, float&);
extern "C" I3D_EXPORT float __cdecl RandFloat();
                              //LS3D publics (not defined yet; LS3D has them in .data before pGlobalIGraph)
extern S_vector UnitVector;
extern S_vector ZeroVector;

                              //zero vector (name is ours); a const in a header: every file that includes it has
                              // its own copy, set by its own dynamic initializer (the first one of the file).
                              // LS3D and LS3DF have one in every C++ file except RADIX_S; most files don't use
                              // it. The initializers in link order (clipping, Filtr3ds, Filtr_ase, ..., IS_source):
// LS3DF 0x100013c0 0x10004850 0x10004870 0x10005160 0x10005180 0x10008390 `dynamic initializer for 'zero_vec''
// LS3DF 0x1000de50 0x1000dea0 0x10016fd0 0x1001a6c0 0x1001c280 0x1001e840 `dynamic initializer for 'zero_vec''
// LS3DF 0x1001ef40 0x100201b0 0x10021550 0x10026900 0x1002c8a0 0x1002ea90 `dynamic initializer for 'zero_vec''
// LS3DF 0x10031800 0x100333b0 0x10034330 0x10036520 0x10039260 0x1003c050 `dynamic initializer for 'zero_vec''
// LS3DF 0x1003eaa0 0x100437d0 0x10045e10 0x10048040 0x1004a860 0x10050890 `dynamic initializer for 'zero_vec''
// LS3DF 0x100529a0 0x10056840 0x10057630 0x10059230 0x1005a120 0x1005a1e0 `dynamic initializer for 'zero_vec''
// LS3DF 0x1005a780 0x1005aab0 0x1005c740 0x1005e380 0x10060c00 0x10060c20 `dynamic initializer for 'zero_vec''
// LS3DF 0x10060c40 0x10061970 0x10061990 0x100658d0 0x10067d00 0x10069de0 `dynamic initializer for 'zero_vec''
// LS3DF 0x1006bd20 0x1006deb0 0x10075800 0x10075bf0 0x10078170 0x1007b350 `dynamic initializer for 'zero_vec''
// LS3DF 0x1007b660 0x1007c280 0x1007d410 0x1007d9b0 `dynamic initializer for 'zero_vec''
const S_vector zero_vec(0.0f, 0.0f, 0.0f);

//----------------------------
// Members used by programs that use the DLL. Defined after zero_vec,
// and declared without comments: header code before zero_vec, also comment lines, moves its initializer in
// LS3DF's objects (docs/codegen.md, "Solved: the order of functions in an object").

inline S_vector2 S_vector2::operator +(const S_vector2 &v) const{ return S_vector2(x + v.x, y + v.y); }
inline S_vector2 &S_vector2::operator +=(const S_vector2 &v){
   x += v.x, y += v.y;
   return *this;
}
                              //component-wise product
inline S_vector2 S_vector2::operator *(const S_vector2 &v) const{ return S_vector2(x * v.x, y * v.y); }
inline S_vector2 S_vector2::operator *(float f) const{ return S_vector2(x * f, y * f); }
inline S_vector2 &S_vector2::operator *=(float f){
   x *= f, y *= f;
   return *this;
}
                              //by the reciprocal
inline S_vector2 S_vector2::operator /(float f) const{
   float r = 1.0f / f;
   return S_vector2(x * r, y * r);
}
inline float S_vector2::Square() const{ return x*x + y*y; }
                              //set to the intersection of the lines p1 + d1 * u and p2 + d2 * t; false: parallel
                              // lines
inline bool S_vector2::GetIntersection(const S_vector2 &p1, const S_vector2 &d1, const S_vector2 &p2,
   const S_vector2 &d2){

   float den = d2.y * d1.x - d2.x * d1.y;
   if(IsAbsMrgZero(den))
      return false;
   float u = (d2.x * (p1.y - p2.y) - d2.y * (p1.x - p2.x)) / den;
   x = p1.x + d1.x * u;
   y = p1.y + d1.y * u;
   return true;
}

inline S_vector &S_vector::operator -=(const S_vector &v){
   x -= v.x;
   y -= v.y;
   z -= v.z;
   return *this;
}
                              //component-wise product
inline S_vector &S_vector::operator *=(const S_vector &v){
   x *= v.x;
   y *= v.y;
   z *= v.z;
   return *this;
}
inline bool S_vector::IsNull() const{ return (x*x + y*y + z*z < MRG_ZERO * MRG_ZERO); }
inline float S_vector::DistanceToPlane(const S_vector &p, const S_vector &n) const{ return Dot(n) - p.Dot(n); }

inline void S_matrix::Zero(){ memset(m, 0, sizeof(m)); }

inline S_quat S_quat::operator +(const S_quat &q) const{ return S_quat(s + q.s, v + q.v); }
                              //original bug: the vectors are added
inline S_quat S_quat::operator -(const S_quat &q) const{ return S_quat(s - q.s, v + q.v); }
inline S_quat &S_quat::operator *=(const S_quat &q){
   float s1 = s;
   s = s * q.s - v.Dot(q.v);
   v = q.v * s1 + v * q.s + v.Cross(q.v);
   return *this;
}
inline S_quat S_quat::operator *(float f) const{ return S_quat(s * f, v * f); }
                              //distance to the line p + dir * u; -1e16 for a too short dir (Insanity3D)
inline float S_vector::DistanceToLine(const S_vector &p, const S_vector &dir) const{
   float dir_2 = dir.Dot(dir);
   if(dir_2 < MRG_ZERO)
      return -1e16f;
   float u = dir.Dot(*this - p) / dir_2;
   return (p + dir * u - *this).Magnitude();
}
inline bool S_vector::operator ==(const S_vector &v) const{ return (x == v.x && y == v.y && z == v.z); }
inline bool S_vector::operator !=(const S_vector &v) const{ return !(*this == v); }
                              //the bits of f as integer (Insanity3D's I3D2.h)
inline unsigned int I3DFloatAsInt(float f){
   union{
      float f1;
      unsigned int i;
   } u;
   u.f1 = f;
   return u.i;
}
                              //true if |f| < MRG_ZERO, compared as floats (name ours)
inline bool IsNearZero(const float &f){ return fabs(f) < MRG_ZERO; }
inline bool S_plane::Intersection(const S_vector &pos, const S_vector &dir, S_vector &ret) const{
   float u = normal.Dot(dir);
   if(IsNearZero(u))
      return false;
   u = -(normal.Dot(pos) + d) / u;
   ret = pos + dir * u;
   return true;
}
#endif

#endif
