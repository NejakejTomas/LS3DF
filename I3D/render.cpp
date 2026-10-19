// Rendering helpers (LS3DF.dll, game 1.2). The file name follows LS3D's render.obj.
// Member names of the help structs are not known; only the members set by the constructors are declared.

#include "IGraph\IGraph_i.h"

                              //render frame counter (written by the render code at LS3DF 0x10062030; name is a
                              // guess; place in the data section not checked)
int render_frame_count;       //LS3DF 0x100afc24

struct ADD_FG_HELP_STRUCT{
   int unknown_00[3];
   int unknown_0c;
   int unknown_10[3];
   int unknown_1c;
   int unknown_20;
   int unknown_24;
   int unknown_28;            //set to 0x400 by the constructor
   int unknown_2c;
   int unknown_30;
   int unknown_34;

   ADD_FG_HELP_STRUCT();
};

//----------------------------

struct ADD_PRTE_HELP_STRUCT{
   int unknown_00;
   int unknown_04;
   int unknown_08;
   int unknown_0c;            //set to 0x2000 by the constructor
   int unknown_10;
   int unknown_14;
   int unknown_18;

   ADD_PRTE_HELP_STRUCT();
};

//----------------------------

static int curr_z_bias;       //LS3DF 0x101c52fc, last value given to D3DRS_ZBIAS

//----------------------------

// LS3DF 0x100659a0
ADD_FG_HELP_STRUCT::ADD_FG_HELP_STRUCT(){
   unknown_1c = 0;
   unknown_20 = 0;
   unknown_24 = 0;
   unknown_28 = 0x400;
   unknown_2c = 0;
   unknown_30 = 0;
   unknown_34 = 0;
   unknown_0c = 0;
}

//----------------------------

// LS3DF 0x100659d0
ADD_PRTE_HELP_STRUCT::ADD_PRTE_HELP_STRUCT(){
   unknown_00 = 0;
   unknown_04 = 0;
   unknown_08 = 0;
   unknown_0c = 0x2000;
   unknown_10 = 0;
   unknown_14 = 0;
   unknown_18 = 0;
}

//----------------------------

// LS3DF 0x100659f0
void setNewZBias(int bias){
   if(curr_z_bias != bias){
      curr_z_bias = bias;
      m_pD3DDevice8->SetRenderState(D3DRS_ZBIAS, bias);
   }
}