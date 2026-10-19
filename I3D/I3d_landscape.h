// Landscape (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_landscape.obj.
// ROAM terrain (names of TRI_TREE_NODE members from the public ROAM sample code). Only partly known: just the
// decompiled methods, vtable order not done yet.

#ifndef __I3D_LANDSCAPE_H
#define __I3D_LANDSCAPE_H

#include "I3D\I3d_visual.h"

                              //node of the binary triangle tree
struct TRI_TREE_NODE{
   TRI_TREE_NODE *left_child;
   TRI_TREE_NODE *right_child;
   TRI_TREE_NODE *base_neighbor;
   TRI_TREE_NODE *left_neighbor;
   TRI_TREE_NODE *right_neighbor;
};

#ifndef GHIDRA_TYPES

class I3D_land_patch: public I3D_visual{
   unsigned char unknown_1dc[0x5f4 - 0x1dc];
   TRI_TREE_NODE base_left;   //+0x5f4
   TRI_TREE_NODE base_right;  //+0x608

public:
//----------------------------
// Reset the triangle tree to the two base triangles.
   virtual void m_Reset();
};

//----------------------------

class I3D_landscape: public I3D_visual{
   unsigned char unknown_1dc[0x62140 - 0x1dc];
   unsigned char *height_map; //+0x62140, 1024 heights per row

public:
   virtual unsigned char I3DAPI GetHeight(int x, int y);
};

#endif   //!GHIDRA_TYPES

#endif
