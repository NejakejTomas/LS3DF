#line 2 "C:\\MyProjects\\engine8\\IGraph\\IGraph.cpp"
#include <windows.h>
#include <mmsystem.h>
#include "IGraph\IGraph.h"

                              //names from LS3D publics (LS3DF 0x101c52b8, 0x101c5300)
unsigned int m_InternalTimer;
unsigned char m_KeyboardData[256];  //DirectInput keyboard state

//----------------------------

// LS3DF 0x10071a30
bool IGraph::TestKey(unsigned char key){
   return (m_KeyboardData[key] >> 7);
}

//----------------------------

// LS3DF 0x100720f0
void IGraph::NullTimer(){
   m_InternalTimer = timeGetTime();
}
