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

// LS3DF 0x1002cf20
void I3DAPI S_matrix::Identity(){
   *this = identity_matrix;
}

//----------------------------

// LS3DF 0x1002e710
float I3DAPI S_vector::CosAngleTo(const S_vector &v) const{
                              //no (float) cast on sqrt: the division is done in double (see docs/ghidra.md)
   float cosine = Dot(v) / sqrt(Square() * v.Square());
   return (float)sqrt((cosine + 1.0f) * 0.5f);
}
