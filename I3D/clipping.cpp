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