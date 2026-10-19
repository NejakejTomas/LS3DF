#include "I3D\I3d_landscape.h"

//----------------------------

                              //like ROAM's Patch::Reset, also with its bug: base_left.left_child is
                              // cleared twice and base_right.right_child not at all
// LS3DF 0x1001f8e0
void I3D_land_patch::m_Reset(){
   base_left.left_child = base_left.right_child = base_right.left_child = base_left.left_child = NULL;
   base_left.base_neighbor = &base_right;
   base_right.base_neighbor = &base_left;
   base_left.right_neighbor = base_left.left_neighbor = base_right.right_neighbor =
      base_right.left_neighbor = NULL;
}

//----------------------------

// LS3DF 0x100201d0
unsigned char I3D_landscape::GetHeight(int x, int y){
   return height_map[y * 1024 + x];
}

//----------------------------
