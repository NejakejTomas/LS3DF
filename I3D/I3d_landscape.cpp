#include "I3D\I3d_landscape.h"
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_driver.h"
#include <new>                //operator delete is throw(): fewer exception states in ~I3D_landscape

                              //rw_data.dll (LS3D: _dtaOpen@8, _dtaRead@12, _dtaClose@4)
extern "C" int __stdcall dtaOpen(const char *name, int mode);
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
extern "C" int __stdcall dtaClose(int handle);

#define LAND_MAX_VERTS        30000       //vertices in the vertex buffer
#define LAND_DETAIL_SCALE     40          //detail texture repeats per texture

                              //vertex of the landscape vertex buffer
struct S_land_vertex{
   float x, y, z;
   unsigned int diffuse;
   float u, v;                //texture
   float detail_u, detail_v;  //detail texture
};

int I3D_landscape::m_NextTriNode;
TRI_TREE_NODE I3D_landscape::m_TriPool[LAND_POOL_SIZE];

static ITexture *land_tex[4], *land_detail_tex;
static IDirect3DVertexBuffer8 *land_vb;
static S_land_vertex *land_verts;   //locked vertex buffer
static int num_land_verts;
                              //texture coordinates per height map step (LS3DF 0x100a710c: a variable in
                              // .data, so its reads stay after the vertex stores)
static float land_tex_scale = 1.0f / LAND_PATCH_SIZE;
// LS3DF 0x1001ef60 `dynamic initializer for 'land_eye_pos''
static S_vector land_eye_pos;     //camera position at the last m_Reset (LS3DF 0x101b42d0)
                              //set by I3D_land_patch::m_Tessellate, not used (LS3DF 0x101b42dc; ROAM's
                              // gFrameVariance)
static int land_frame_variance;
                              //render frame counter (render code; LS3DF 0x100afc24; name is a guess)
extern unsigned int RenderNumber;

//----------------------------

// LS3DF 0x1001ef70
I3D_land_patch::I3D_land_patch(){
   unknown_1d4 = VISUAL_TYPE_LAND_PATCH;
}

//----------------------------

// LS3DF 0x1001efc0
I3D_land_patch::~I3D_land_patch(){
}

//----------------------------

// LS3DF 0x1001efe0
void I3D_land_patch::m_Split(TRI_TREE_NODE *tri){
                              //already split
   if(tri->left_child)
      return;
                              //base neighbor must be in a diamond with us
   if(tri->base_neighbor && tri->base_neighbor->base_neighbor != tri)
      m_Split(tri->base_neighbor);

   tri->left_child = I3D_landscape::m_AllocateTri();
   tri->right_child = I3D_landscape::m_AllocateTri();
                              //out of memory
   if(!tri->left_child)
      return;

   tri->left_child->base_neighbor = tri->left_neighbor;
   tri->left_child->left_neighbor = tri->right_child;
   tri->right_child->base_neighbor = tri->right_neighbor;
   tri->right_child->right_neighbor = tri->left_child;

   if(tri->left_neighbor){
      if(tri->left_neighbor->base_neighbor == tri)
         tri->left_neighbor->base_neighbor = tri->left_child;
      else
      if(tri->left_neighbor->left_neighbor == tri)
         tri->left_neighbor->left_neighbor = tri->left_child;
      else
      if(tri->left_neighbor->right_neighbor == tri)
         tri->left_neighbor->right_neighbor = tri->left_child;
   }
   if(tri->right_neighbor){
      if(tri->right_neighbor->base_neighbor == tri)
         tri->right_neighbor->base_neighbor = tri->right_child;
      else
      if(tri->right_neighbor->right_neighbor == tri)
         tri->right_neighbor->right_neighbor = tri->right_child;
      else
      if(tri->right_neighbor->left_neighbor == tri)
         tri->right_neighbor->left_neighbor = tri->right_child;
   }
   if(tri->base_neighbor){
      if(tri->base_neighbor->left_child){
         tri->base_neighbor->left_child->right_neighbor = tri->right_child;
         tri->base_neighbor->right_child->left_neighbor = tri->left_child;
         tri->left_child->right_neighbor = tri->base_neighbor->right_child;
         tri->right_child->left_neighbor = tri->base_neighbor->left_child;
      }else
         m_Split(tri->base_neighbor);
   }else{
      tri->left_child->right_neighbor = NULL;
      tri->right_child->left_neighbor = NULL;
   }
}

//----------------------------

// LS3DF 0x1001f140
void I3D_land_patch::m_RecursTessellate(TRI_TREE_NODE *tri, int left_x, int left_y, int right_x, int right_y,
   int apex_x, int apex_y, int node){

   int center_x = (left_x + right_x) >> 1;
   int center_y = (left_y + right_y) >> 1;
   m_Split(tri);
   if(tri->left_child && node < (1 << LAND_TESS_DEPTH)){
      m_RecursTessellate(tri->left_child, apex_x, apex_y, left_x, left_y, center_x, center_y, node << 1);
      m_RecursTessellate(tri->right_child, right_x, right_y, apex_x, apex_y, center_x, center_y, 1 + (node << 1));
   }
}

//----------------------------
                              //add one vertex to the landscape vertex buffer
#define ADD_VERTEX(vx, vy, vz) \
   land_verts[num_land_verts].x = (float)vx; \
   land_verts[num_land_verts].y = vy; \
   land_verts[num_land_verts].z = (float)vz; \
   land_verts[num_land_verts].diffuse = 0xffffffff; \
   land_verts[num_land_verts].u = (float)vx * land_tex_scale; \
   land_verts[num_land_verts].v = (float)vz * land_tex_scale; \
   land_verts[num_land_verts].detail_u = (float)(vx * LAND_DETAIL_SCALE) * land_tex_scale; \
   land_verts[num_land_verts].detail_v = (float)(vz * LAND_DETAIL_SCALE) * land_tex_scale; \
   num_land_verts++;

// LS3DF 0x1001f1e0
void I3D_land_patch::m_RecursRender(TRI_TREE_NODE *tri, int left_x, int left_y, int right_x, int right_y,
   int apex_x, int apex_y){

   if(tri->left_child){
      int center_x = (left_x + right_x) >> 1;
      int center_y = (left_y + right_y) >> 1;
      m_RecursRender(tri->left_child, apex_x, apex_y, left_x, left_y, center_x, center_y);
      m_RecursRender(tri->right_child, right_x, right_y, apex_x, apex_y, center_x, center_y);
   }else{
      float left_z = height_map[left_y * LAND_MAP_SIZE + left_x];
      float right_z = height_map[right_y * LAND_MAP_SIZE + right_x];
      float apex_z = height_map[apex_y * LAND_MAP_SIZE + apex_x];
      ADD_VERTEX(left_x, left_z, left_y);
      ADD_VERTEX(right_x, right_z, right_y);
      ADD_VERTEX(apex_x, apex_z, apex_y);
   }
}

//----------------------------

// LS3DF 0x1001f570
unsigned char I3D_land_patch::m_RecursComputeVariance(int left_x, int left_y, unsigned char left_z,
   int right_x, int right_y, unsigned char right_z, int apex_x, int apex_y, unsigned char apex_z, int node){

   int center_x = (left_x + right_x) >> 1;
   int center_y = (left_y + right_y) >> 1;
   unsigned char center_z = height_map[center_y * LAND_MAP_SIZE + center_x];
   unsigned char variance = abs((int)center_z - (((int)left_z + (int)right_z) >> 1));
                              //go down while the triangle is big enough
   if(abs(left_x - right_x) >= 8 || abs(left_y - right_y) >= 8){
      unsigned char v = m_RecursComputeVariance(apex_x, apex_y, apex_z, left_x, left_y, left_z,
         center_x, center_y, center_z, node << 1);
      if(variance <= v)
         variance = v;
      v = m_RecursComputeVariance(right_x, right_y, right_z, apex_x, apex_y, apex_z,
         center_x, center_y, center_z, 1 + (node << 1));
      if(variance <= v)
         variance = v;
   }
   if(node < (1 << LAND_VARIANCE_DEPTH))
      current_variance[node] = 1 + variance;
   return variance;
}

//----------------------------

                              //ROAM's bug again: base_right.right_child is not cleared
//not 100%: LS3DF stores height_map later (after world_y) and swaps ecx/esi in the height loop; statement order
// and the member reads in the loop as in ROAM's Patch::Init
// LS3DF 0x1001f690
void I3D_land_patch::m_Init(int height_x, int height_y, int world_x, int world_y, unsigned char *hmap){

   base_left.right_neighbor = base_left.left_neighbor = base_right.right_neighbor =
      base_right.left_neighbor = base_left.left_child = base_left.right_child =
      base_right.left_child = base_left.left_child = NULL;
   base_left.base_neighbor = &base_right;
   base_right.base_neighbor = &base_left;
   this->world_x = world_x;
   this->world_y = world_y;
   height_map = &hmap[height_y * LAND_MAP_SIZE + height_x];
   variance_dirty = true;
                              //height range of the patch
   float max_height = 0.0f, min_height = 255.0f;
   for(int y = this->world_y; y < this->world_y + LAND_PATCH_SIZE; y++){
      for(int x = this->world_x; x < this->world_x + LAND_PATCH_SIZE; x++){
         float h = hmap[y * LAND_MAP_SIZE + x];
         if(h > max_height)
            max_height = h;
         if(h < min_height)
            min_height = h;
      }
   }
                              //bounding volume (as I3D_visual::SetBoundVolume)
   I3D_bbox bbox;
   bbox.min = S_vector(0.0f, min_height, 0.0f);
   bbox.max = S_vector((float)LAND_PATCH_SIZE, max_height, (float)LAND_PATCH_SIZE);
   S_vector half_size = (bbox.max - bbox.min) * 0.5f;
   texture = NULL;
   bound_volume.bbox = bbox;
   bound_volume.bsphere.pos = bbox.min + half_size;
   bound_volume.bsphere.radius = half_size.Magnitude();
   if(!(vis_flags & VISF_0040))
      vis_flags &= ~VISF_40000;

   frm_flags &= ~(FRMF_HR_BOUND_VALID | FRMF_HR_BOUND_VALID_W);
                              //frame position (as LS3D's I3D_frame::SetPos); frm_flags 0x80 not known
   if(!(frm_flags & 0x80)){
      f_matrix.m[3][0] = (float)this->world_x;
      f_matrix.m[3][1] = 0.0f;
      f_matrix.m[3][2] = (float)this->world_y;
      frm_flags = (frm_flags & ~(FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W)) | FRMF_CHANGED_2;
   }
}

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

// LS3DF 0x1001f920
void I3D_land_patch::m_ComputeVariance(){

   current_variance = variance_left;
   m_RecursComputeVariance(0, LAND_PATCH_SIZE, height_map[LAND_PATCH_SIZE * LAND_MAP_SIZE],
      LAND_PATCH_SIZE, 0, height_map[LAND_PATCH_SIZE],
      0, 0, height_map[0],
      1);

   current_variance = variance_right;
   m_RecursComputeVariance(LAND_PATCH_SIZE, 0, height_map[LAND_PATCH_SIZE],
      0, LAND_PATCH_SIZE, height_map[LAND_PATCH_SIZE * LAND_MAP_SIZE],
      LAND_PATCH_SIZE, LAND_PATCH_SIZE, height_map[LAND_PATCH_SIZE * LAND_MAP_SIZE + LAND_PATCH_SIZE],
      1);

   variance_dirty = false;
}

//----------------------------

// LS3DF 0x1001f9b0
void I3D_land_patch::m_Tessellate(){
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
                              //frame variance from the distance (in x, z) of the camera to the bounding sphere
   float radius = unknown_184.bsphere.radius;
   S_vector pos = unknown_184.bsphere.pos;
   float dx = land_eye_pos.x - pos.x;
   float dz = land_eye_pos.z - pos.z;
   float dist = (float)sqrt(dx * dx + dz * dz);
   if(radius > dist)
      dist = radius;
   land_frame_variance = (int)(512.0f / ((dist - radius) * (1.0f / 300.0f) + 1.0f));

   current_variance = variance_left;
   m_RecursTessellate(&base_left, world_x, world_y + LAND_PATCH_SIZE, world_x + LAND_PATCH_SIZE, world_y,
      world_x, world_y, 1);
   current_variance = variance_right;
   m_RecursTessellate(&base_right, world_x + LAND_PATCH_SIZE, world_y, world_x, world_y + LAND_PATCH_SIZE,
      world_x + LAND_PATCH_SIZE, world_y + LAND_PATCH_SIZE, 1);
}

//----------------------------

// LS3DF 0x1001fac0
void I3D_land_patch::m_Render(){
   num_land_verts = 0;
   if(FAILED(land_vb->Lock(0, 0, (BYTE**)&land_verts, D3DLOCK_NOSYSLOCK)))
      dbgPrintf("nepodaril se LOCK !");
   m_RecursRender(&base_left, 0, LAND_PATCH_SIZE, LAND_PATCH_SIZE, 0, 0, 0);
   m_RecursRender(&base_right, LAND_PATCH_SIZE, 0, 0, LAND_PATCH_SIZE, LAND_PATCH_SIZE, LAND_PATCH_SIZE);
   land_vb->Unlock();
   pGlobalIGraph->SetWorldMatrix(GetMatrix());
   m_pD3DDevice8->SetTexture(0, texture ? texture->d3d_texture : NULL);
   m_pD3DDevice8->DrawPrimitive(D3DPT_TRIANGLELIST, 0, num_land_verts / 3);
}

//----------------------------
                              //LS3DF has no own code: folded with I3D_driver::m_RecomputeUsedVRAM (same code)
// LS3DF 0x10087ec0
void I3D_land_patch::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
}

//----------------------------

// LS3DF 0x1001fbb0
I3D_landscape::I3D_landscape(){
   type = FRAME_LANDSCAPE;
                              //register in the driver's landscape list
   C_list<I3D_landscape*> &landscapes = pI3DDriver->landscapes;
   if(!landscapes.exist(this))
      landscapes.push_back(this);
}

//----------------------------

// LS3DF 0x1001fcc0
I3D_landscape::~I3D_landscape(){
   pI3DDriver->landscapes.fast_pop(this);
   if(height_map)
      delete[] height_map;
}

//----------------------------

// LS3DF 0x1001fd90
void I3D_landscape::Open(const char *name, unsigned int flags){

   unsigned char *hmap;
   if(flags > 0){
      const int size = (LAND_MAP_SIZE + 1) * (LAND_MAP_SIZE + 1);
      hmap = new unsigned char[size];
      memset(hmap, 0, size);
      if(!hmap)
         return;
                              //note: reads only when dtaOpen returns 0
      int h = dtaOpen(name, 0);
      if(!h){
         dtaRead(h, hmap, size);
         dtaClose(h);
      }
   }else
      hmap = (unsigned char*)name;
   height_map = hmap;

   pGlobalIGraph->CreateITexture("LandTex0.tga", NULL, 0x1400, &land_tex[0]);
   pGlobalIGraph->CreateITexture("LandTex1.tga", NULL, 0x1400, &land_tex[1]);
   pGlobalIGraph->CreateITexture("LandTex2.tga", NULL, 0x1400, &land_tex[2]);
   pGlobalIGraph->CreateITexture("LandTex3.tga", NULL, 0x1400, &land_tex[3]);
   pGlobalIGraph->CreateITexture("LandDetail.bmp", NULL, 0x1400, &land_detail_tex);

   for(int y = 0; y < LAND_NUM_PATCHES_PER_SIDE; y++){
      for(int x = 0; x < LAND_NUM_PATCHES_PER_SIDE; x++){
         pGlobalIGraph->SetAppNameDebug("Creating landscape patch: %i/%i",
            y * LAND_NUM_PATCHES_PER_SIDE + x + 1, LAND_NUM_PATCHES_PER_SIDE * LAND_NUM_PATCHES_PER_SIDE);
         I3D_land_patch *patch = &patches[y][x];
         patch->m_Init(x * LAND_PATCH_SIZE, y * LAND_PATCH_SIZE, x * LAND_PATCH_SIZE, y * LAND_PATCH_SIZE,
            height_map);
         patch->m_ComputeVariance();
         patch->LinkTo(this, 0);
      }
   }
   HRESULT hr = m_pD3DDevice8->CreateVertexBuffer(LAND_MAX_VERTS * sizeof(S_land_vertex),
      D3DUSAGE_WRITEONLY | D3DUSAGE_SOFTWAREPROCESSING, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2,
      D3DPOOL_MANAGED, &land_vb);
   if(FAILED(hr))
      dbgPrintf("nepodaril se vyrobit VB !");
}

//----------------------------

// LS3DF 0x1001ff30
void I3D_landscape::m_Reset(){
   m_NextTriNode = 0;
   land_eye_pos = (const S_vector&)pCurrentCamera->GetMatrix().m[3];
   for(int y = 0; y < LAND_NUM_PATCHES_PER_SIDE; y++){
      for(int x = 0; x < LAND_NUM_PATCHES_PER_SIDE; x++){
         I3D_land_patch *patch = &patches[y][x];
         patch->m_Reset();
         if(patch->variance_dirty)
            patch->m_ComputeVariance();
                              //visible in the last rendered frame: link it to its neighbors
         if(RenderNumber == patch->last_render){
            if(x > 0)
               patch->base_left.left_neighbor = &patches[y][x - 1].base_right;
            else
               patch->base_left.left_neighbor = NULL;
            if(x < LAND_NUM_PATCHES_PER_SIDE - 1)
               patch->base_right.left_neighbor = &patches[y][x + 1].base_left;
            else
               patch->base_right.left_neighbor = NULL;
            if(y > 0)
               patch->base_left.right_neighbor = &patches[y - 1][x].base_right;
            else
               patch->base_left.right_neighbor = NULL;
            if(y < LAND_NUM_PATCHES_PER_SIDE - 1)
               patch->base_right.right_neighbor = &patches[y + 1][x].base_left;
            else
               patch->base_right.right_neighbor = NULL;
         }
      }
   }
}
//----------------------------

// LS3DF 0x10020010
void I3D_landscape::m_Tessellate(){
                              //only the patches visible in the last rendered frame
   I3D_land_patch *patch = &patches[0][0];
   for(int i = LAND_NUM_PATCHES_PER_SIDE * LAND_NUM_PATCHES_PER_SIDE; i--; patch++){
      if(RenderNumber == patch->last_render)
         patch->m_Tessellate();
   }
}

//----------------------------

// LS3DF 0x10020040
void I3D_landscape::m_Render(){
   setNewCullState(D3DCULL_CCW);
   SetVertexFormat(VF_LVERTEX2);
   m_pD3DDevice8->SetStreamSource(0, land_vb, sizeof(S_land_vertex));
   m_pD3DDevice8->SetTexture(1, land_tex[0] ? land_tex[0]->d3d_texture : NULL);
   setNewAlphaState((ALPHA_STATE)0);
   setNewColorOp1(D3DTOP_MODULATE);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
   I3D_land_patch *patch = &patches[0][0];
   for(int i = LAND_NUM_PATCHES_PER_SIDE * LAND_NUM_PATCHES_PER_SIDE; i--; patch++){
      if(RenderNumber == patch->last_render)
         patch->m_Render();
   }
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
}

//----------------------------

// LS3DF 0x100201d0
unsigned char I3D_landscape::GetHeight(int x, int y){
   return height_map[y * LAND_MAP_SIZE + x];
}

//----------------------------
