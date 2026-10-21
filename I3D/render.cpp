// Rendering helpers (LS3DF.dll, game 1.2). The file name follows LS3D's render.obj.
// Member names of the help structs are not known; only the members set by the constructors are declared.

#include "IGraph\IGraph_i.h"
#include "I3D\render.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_camera.h"

                              //areas the camera is in (LS3D name; dynamic initializer LS3DF 0x10061cd0)
C_list<I3D_area*> CurrentActiveAreaList(32);   //LS3DF 0x101c4ce4
I3D_camera *pCurrentCamera;   //LS3DF 0x101c4cf8
                              //sectors of the camera (LS3D names)
I3D_sector *pPrevLastCameraSector;  //LS3DF 0x101c4cfc
I3D_sector *pLastCameraSector;      //LS3DF 0x101c4d00

                              //render frame counter (written by the render code at LS3DF 0x10062030; place in
                              // the data section not checked)
unsigned int RenderNumber;    //LS3DF 0x100afc24

bool RecomputeAllGeometry = true;   //LS3DF 0x100a93f0 (LS3D public; place in the data section not checked)

                              //element of ADD_PRTE_HELP_STRUCT::elements (LS3D name; size 8, members not known)
struct RENDER_PRTE_HELP_STRUCT{
   int unknown_00;
   int unknown_04;
};

struct ADD_PRTE_HELP_STRUCT{
   S_help_list<RENDER_PRTE_HELP_STRUCT> elements;   //+0x00
   S_help_buffer buffer;      //+0x10

   ADD_PRTE_HELP_STRUCT();
   ~ADD_PRTE_HELP_STRUCT();
};

//----------------------------

static int curr_z_bias;       //LS3DF 0x101c52fc, last value given to D3DRS_ZBIAS

//----------------------------

// LS3DF 0x10061da0
ADD_FG_HELP_STRUCT::~ADD_FG_HELP_STRUCT(){
   buffer.Free();
   fgroups.Free();
}

//----------------------------

// LS3DF 0x10061e00
ADD_PRTE_HELP_STRUCT::~ADD_PRTE_HELP_STRUCT(){
   buffer.Free();
   elements.Free();
}

//----------------------------

// LS3DF 0x10062010
LS3D_RESULT I3D_driver::initRender(){
   CloseParticle();
   InitParticle();
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10062020
void I3D_driver::closeRender(){
   CloseParticle();
}

//----------------------------

// LS3DF 0x100659a0
ADD_FG_HELP_STRUCT::ADD_FG_HELP_STRUCT(){
   fgroups.Init(0x400);
   buffer.Init();
   unknown_0c = 0;
}

//----------------------------

// LS3DF 0x100659d0
ADD_PRTE_HELP_STRUCT::ADD_PRTE_HELP_STRUCT(){
   elements.Init(0x2000);
   buffer.Init();
}

//----------------------------

// LS3DF 0x100659f0
void setNewZBias(int bias){
   if(curr_z_bias != bias){
      curr_z_bias = bias;
      m_pD3DDevice8->SetRenderState(D3DRS_ZBIAS, bias);
   }
}