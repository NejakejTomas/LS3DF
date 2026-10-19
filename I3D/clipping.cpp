// Mesh clipping (LS3DF.dll, game 1.2). The file name follows LS3D's clipping.obj.
// Global names are not known; they are named after what the code does with them.

#include "I3D\I3d_math.h"

int clip_counter_0;           //LS3DF 0x100af3bc
int clip_counter_1;           //LS3DF 0x100aef34, used by ReserveClipArrays
int clip_counter_2;           //LS3DF 0x100af3b4, used by ReserveClipArrays
int clip_counter_3;           //LS3DF 0x100aef58
int clip_counter_4;           //LS3DF 0x100aef5c
int clip_counter_5;           //LS3DF 0x100aef60
int clip_counter_6;           //LS3DF 0x100af3c4
                              //set by SetClipParams (meaning of the values not known yet)
const S_matrix *clip_matrix_0;   //LS3DF 0x100af3a4
const S_matrix *clip_matrix_1;   //LS3DF 0x100aef80
bool clip_flag;               //LS3DF 0x100aef3c
float clip_param_0;           //LS3DF 0x100af394
float clip_param_1;           //LS3DF 0x100aef50
float clip_param_2;           //LS3DF 0x100aef7c
float clip_scale_zx;          //LS3DF 0x100af3a0, scale.z / scale.x of clip_matrix_1
float clip_scale_zy;          //LS3DF 0x100af39c, scale.z / scale.y of clip_matrix_1
float clip_inv_param_2;       //LS3DF 0x100aef78, 1 / clip_param_2 (1e8 for about 0)
bool clip_param_2_is_one;     //LS3DF 0x100aef30, clip_param_2 > .999

//----------------------------

// LS3DF 0x10001010
void SetClipParams(const S_matrix &m0, const S_matrix &m1, bool flag, float param_0, float param_1, float param_2){
   clip_matrix_0 = &m0;
   clip_matrix_1 = &m1;
   clip_flag = flag;
   S_vector scale = m1.GetScale();
   clip_param_0 = param_0;
   clip_param_1 = param_1;
   clip_param_2 = param_2;
   clip_scale_zx = scale.z / scale.x;
   clip_scale_zy = scale.z / scale.y;
   clip_inv_param_2 = (param_2 < MRG_ZERO) ? 1e8f : 1.0f / param_2;
   clip_param_2_is_one = (param_2 > .999f);
}

//----------------------------

// LS3DF 0x100010c0
void BeginClipping(){
   clip_counter_0 = 0;
   clip_counter_1 = 0;
   clip_counter_2 = 0;
   clip_counter_3 = 0;
   clip_counter_4 = 0;
   clip_counter_5 = 0;
   clip_counter_6 = 0;
}

//----------------------------
                              //A static array of objects with an empty inline constructor, defined here
                              // (after ReserveClipArrays), makes VC6 emit the `vector constructor iterator'
                              // at LS3DF 0x10001340. Its empty dynamic initializer is folded with an equal one
                              // by the linker. Type, name and size are guesses.
// LS3DF 0x10001340
static S_vector clip_verts[16];