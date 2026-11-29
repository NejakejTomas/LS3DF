// Landscape (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_landscape.obj.
// ROAM terrain, based on Bryan Turner's public "ROAM Simplistic Implementation" (names of the TRI_TREE_NODE
// members and of the patch methods come from there). I3D_landscape is a frame with 16 x 16 embedded patches.
// I3D_land_patch virtual methods in LS3DF vtable order (after I3D_visual's 28 entries).

#ifndef __I3D_LANDSCAPE_H
#define __I3D_LANDSCAPE_H

#include "I3D\I3d_visual.h"

#define LAND_MAP_SIZE         1024        //heights per row of the height map
#define LAND_PATCH_SIZE       64          //heights per patch side
#define LAND_NUM_PATCHES_PER_SIDE (LAND_MAP_SIZE / LAND_PATCH_SIZE)
#define LAND_VARIANCE_DEPTH   9           //depth of the variance tree
#define LAND_TESS_DEPTH       11          //max. depth of RecursTessellate
#define LAND_POOL_SIZE        50000       //triangle nodes in the pool
                              //visual type of I3D_land_patch ("LNDP"); not in I3D_VISUAL_TYPE (name is ours)
#define VISUAL_TYPE_LAND_PATCH 0x50444e4c

                              //node of the binary triangle tree
struct TRI_TREE_NODE{
   TRI_TREE_NODE *left_child;
   TRI_TREE_NODE *right_child;
   TRI_TREE_NODE *base_neighbor;
   TRI_TREE_NODE *left_neighbor;
   TRI_TREE_NODE *right_neighbor;
};

#ifndef GHIDRA_TYPES

class ITexture;

class I3D_land_patch: public I3D_visual{
   friend class I3D_landscape;   //m_Reset links the patches
   friend class I3D_driver;   //CreateVisual
   unsigned char *height_map; //+0x1e0, first height of this patch in the landscape's height map
   int world_x, world_y;      //+0x1e4
                              //+0x1ec, variance trees of the two base triangles
   unsigned char variance_left[1 << LAND_VARIANCE_DEPTH];
   unsigned char variance_right[1 << LAND_VARIANCE_DEPTH];
   unsigned char *current_variance; //+0x5ec, tree used by RecursComputeVariance
   bool variance_dirty;       //+0x5f0
   TRI_TREE_NODE base_left;   //+0x5f4
   TRI_TREE_NODE base_right;  //+0x608
   ITexture *texture;         //+0x61c, drawn by m_Render; m_Init sets NULL (name is ours)

protected:
   I3D_land_patch();
// LS3DF 0x1001efa0 I3D_land_patch::`scalar deleting destructor'
   ~I3D_land_patch();

public:
//----------------------------
// Set up the patch at height map position (height_x, height_y) and world position (world_x, world_y); also
// sets the bounding volume and the frame position.
   virtual void m_Init(int height_x, int height_y, int world_x, int world_y, unsigned char *hmap);

//----------------------------
// Reset the triangle tree to the two base triangles.
   virtual void m_Reset();

//----------------------------
// Split the triangle trees of both base triangles.
   virtual void m_Tessellate();

//----------------------------
// Write the leaf triangles into the landscape vertex buffer and draw them.
   virtual void m_Render();

//----------------------------
// Compute the variance trees of both base triangles.
   virtual void m_ComputeVariance();

//----------------------------
// Split a triangle into two children (and its base neighbor, to keep the mesh without cracks).
   virtual void m_Split(TRI_TREE_NODE *tri);

//----------------------------
// Split triangles down the tree (no variance test in LS3DF: splits until LAND_TESS_DEPTH).
   virtual void m_RecursTessellate(TRI_TREE_NODE *tri, int left_x, int left_y, int right_x, int right_y,
      int apex_x, int apex_y, int node);

//----------------------------
// Write the leaf triangles into the landscape vertex buffer.
   virtual void m_RecursRender(TRI_TREE_NODE *tri, int left_x, int left_y, int right_x, int right_y,
      int apex_x, int apex_y);

//----------------------------
// Compute the variance of a triangle and its children; stores it in current_variance.
   virtual unsigned char m_RecursComputeVariance(int left_x, int left_y, unsigned char left_z,
      int right_x, int right_y, unsigned char right_z, int apex_x, int apex_y, unsigned char apex_z, int node);
protected:
//----------------------------
// Does nothing: the patch is drawn by m_Render.
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

//----------------------------

class I3D_landscape: public I3D_frame{
   friend class I3D_land_patch;  //m_AllocateTri

                              //+0x140
   I3D_land_patch patches[LAND_NUM_PATCHES_PER_SIDE][LAND_NUM_PATCHES_PER_SIDE];
   unsigned char *height_map; //+0x62140, LAND_MAP_SIZE heights per row

   friend class I3D_driver;
   I3D_landscape();

//----------------------------
// Remove the landscape from the driver's landscape list; free the height map.
// LS3DF 0x1001fca0 I3D_landscape::`scalar deleting destructor'
   virtual ~I3D_landscape();  //LS3D: ??_GI3D_landscape@@EAEPAXI@Z

protected:                    //LS3D's decorated names (also LS3DF's .bss order)
   static int m_NextTriNode;
   static TRI_TREE_NODE m_TriPool[LAND_POOL_SIZE];

//----------------------------
// Get a cleared node from the pool, NULL if the pool is used up.
   static inline TRI_TREE_NODE *__fastcall m_AllocateTri(){
      if(m_NextTriNode >= LAND_POOL_SIZE)
         return NULL;
      TRI_TREE_NODE *tri = &m_TriPool[m_NextTriNode++];
      tri->left_child = tri->right_child = NULL;
      return tri;
   }

public:
//----------------------------
// Load the height map from file 'name'; if flags is 0, 'name' is the height map itself. Then set up the
// patches and create the vertex buffer.
   virtual void I3DAPI Open(const char *name, unsigned int flags);

//----------------------------
// Reset the patches before tessellation: recompute changed variances and link the visible patches.
   void m_Reset();

//----------------------------
// Tessellate the patches visible in the last rendered frame.
   void m_Tessellate();

//----------------------------
// Render the patches visible in the last rendered frame.
   void m_Render();

//----------------------------
// LS3DF 0x100201d0
   virtual unsigned char I3DAPI GetHeight(int x, int y){ return height_map[y * LAND_MAP_SIZE + x]; }
};

#endif   //!GHIDRA_TYPES

#endif
