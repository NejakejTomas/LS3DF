#include "I3D\lightmap.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_math.h"
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"
#include <math.h>
#include <assert.h>

                              //16-bit pixel with alpha 1 from 8-bit color channels
#define RGB_TO_1555(r, g, b)  (unsigned short)(0x8000 | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3))
#define RGB_TO_565(r, g, b)   (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))

                              //all lightmap textures, sorted by the free area (rect_area; name is a guess)
// LS3DF 0x1005d010 `dynamic initializer for 'curr_txt_blocks''
static C_list<TEXBL_STRUCT> curr_txt_blocks(3);   //hash-fitted name

//----------------------------

                              //inlined in LS3DF (no copy left after linking)
void FillRect(RECT *rc, ITexture *tex, DWORD color){

   tex->Fill(rc, color, 0);
}

//----------------------------

// LS3DF 0x1005d090
bool LightMap::m_ConvertRGB(unsigned short size_x, unsigned short size_y, void *src, void **dst){

   if(size_x == LM_COLOR_RECT_SIZE && size_y == LM_COLOR_RECT_SIZE)
      return true;
   D3DFORMAT format;
   if(renderState[RS_LMTRUECOLOR] && m_TrueColorTexturePixelFormat)
      format = m_TrueColorTexturePixelFormat;
   else
      format = m_Alpha1TexturePixelFormat;
                              //dithering: color errors of the current and the next line, with one more
                              // pixel on each side
   S_vector *errors = NULL;
   if((format == D3DFMT_X1R5G5B5 || format == D3DFMT_A1R5G5B5) && renderState[RS_LMDITHER]){
      errors = new S_vector[(size_x + 2) * (size_y + 1)];
      memset(errors, 0, (size_x + 2) * (size_y + 1) * sizeof(S_vector));
   }
   unsigned char *pixel = (unsigned char*)src;
   switch(format){
   case D3DFMT_X1R5G5B5:
   case D3DFMT_A1R5G5B5:
      {
         *dst = new unsigned short[size_x * size_y];
         if(renderState[RS_LMDITHER]){
            for(int y = 0; y < size_y; y++){
               for(int x = 0; x < size_x; x++){
                  float r = (float)*pixel++ + errors[(size_x + 2) * y + x + 1].x;
                  float g = (float)*pixel++ + errors[(size_x + 2) * y + x + 1].y;
                              //the pointer moves past b at the end of the loop (LS3DF's order)
                  float b = (float)*pixel + errors[(size_x + 2) * y + x + 1].z;
                              //Floyd-Steinberg: the 3 lost bits go 7/16 to the right, 3/16, 5/16 and 1/16
                              // to the pixels below
                  float lost_r = (float)(fmod(r, 8.0) / 16.0);
                  float lost_g = (float)(fmod(g, 8.0) / 16.0);
                  float lost_b = (float)(fmod(b, 8.0) / 16.0);
                  errors[(size_x + 2) * y + x + 2].x += lost_r * 7.0f;
                  errors[(size_x + 2) * y + x + 2].y += lost_g * 7.0f;
                  errors[(size_x + 2) * y + x + 2].z += lost_b * 7.0f;
                  errors[(size_x + 2) * (y + 1) + x].x += lost_r * 3.0f;
                  errors[(size_x + 2) * (y + 1) + x].y += lost_g * 3.0f;
                  errors[(size_x + 2) * (y + 1) + x].z += lost_b * 3.0f;
                  errors[(size_x + 2) * (y + 1) + x + 1].x += lost_r * 5.0f;
                  errors[(size_x + 2) * (y + 1) + x + 1].y += lost_g * 5.0f;
                  errors[(size_x + 2) * (y + 1) + x + 1].z += lost_b * 5.0f;
                  errors[(size_x + 2) * (y + 1) + x + 2].x += lost_r;
                  errors[(size_x + 2) * (y + 1) + x + 2].y += lost_g;
                  errors[(size_x + 2) * (y + 1) + x + 2].z += lost_b;
                  if(r > 255.0f) r = 255.0f;
                  if(g > 255.0f) g = 255.0f;
                  if(b > 255.0f) b = 255.0f;
                  int ir = FloatToInt(r), ig = FloatToInt(g), ib = FloatToInt(b);
                              //1555 written out, not RGB_TO_1555 (the masks give other code)
                  ((unsigned short*)*dst)[y * size_x + x] =
                     (unsigned short)(0x8000 | ((ir & 0xf8) << 7) | ((ig & 0xf8) << 2) | ((ib >> 3) & 0x1f));
                  pixel++;
               }
            }
         }else{
            for(int y = 0; y < size_y; y++){
               for(int x = 0; x < size_x; x++){
                  unsigned char r = *pixel++, g = *pixel++;
                  ((unsigned short*)*dst)[y * size_x + x] =
                     (unsigned short)(0x8000 | ((r & 0xf8) << 7) | ((g & 0xf8) << 2) | ((*pixel++ >> 3) & 0x1f));
               }
            }
         }
      }
      break;
   case D3DFMT_R8G8B8:
   case D3DFMT_A8R8G8B8:
   case D3DFMT_X8R8G8B8:
   case D3DFMT_L8:
      *dst = new unsigned char[size_x * size_y * 3];
      memcpy(*dst, pixel, size_x * size_y * 3);
      break;
   default:
                              //LS3D calls dbgExit here
      delete[] errors;
      return false;
   }
   delete[] errors;
   return true;
}

//----------------------------

// LS3DF 0x1005d520
LightMap::LightMap():
   offsets(10),
   rect_indices(64)
{
   texture = NULL;
   rect_infos = NULL;
}

//----------------------------

                              //the 3 asserts are invented: m_CreateLM needs 3 or more for LS3DF's inline
                              // decisions (see docs/todo-after-matching.md)
inline void LightMap::m_EraseRectList(TEXBL_STRUCT *tb){

   assert(tb);
   assert(tb->offsets.size() >= 0);
   tb->offsets.clear();
   RECT_STRUCT *rs = tb->first_rect;
   while(rs){
      assert(tb->rect_area >= rs->area);
      RECT_STRUCT *next = rs->next;
      tb->rect_area -= rs->area;
      delete rs;
      rs = next;
   }
}

//----------------------------

                              //the 22 asserts are invented: their count (20 to 24 work) gives LS3DF's inline
                              // decisions (see docs/todo-after-matching.md)
                              //'found' instead of a return in the loop: one copy of tb's destructor, so the
                              // insert's operator= call merges with push_back's as in LS3DF
// LS3DF 0x1005d550
LightMap::~LightMap(){

   if(!texture)
      return;
   if(texture->Release() <= 0){
                              //the texture is deleted: remove its block
      pI3DDriver->lm_textures.fast_pop(texture);
      pI3DDriver->m_RecomputeUsedVRAM();
      for(int i = 0; i < curr_txt_blocks.size(); i++){
         if(curr_txt_blocks[i].texture == texture){
            m_EraseRectList(&curr_txt_blocks[i]);
            curr_txt_blocks.remove(i);
            break;
         }
      }
      return;
   }
                              //give the rectangles back to the block and sort it into the list again
   int i;
   for(i = curr_txt_blocks.size(); i--; ){
      if(curr_txt_blocks[i].texture == texture)
         break;
   }
   if(i <= -1)
      return;
                              //tb shares offsets.data with the list element; it is always empty (m_CreateLM
                              // clears it), so remove() frees nothing that tb uses
   TEXBL_STRUCT tb;
   memcpy(&tb, &curr_txt_blocks[i], sizeof(tb));
   curr_txt_blocks.remove(i);
   for(int j = 0; j < rect_indices.size(); j++){
      assert(j < rect_indices.size());
      assert(j < offsets.size());
      assert(rect_indices[j] >= 0);
      assert(rect_infos);
      assert(texture);
      RECT rc;
      assert(offsets[j].x >= 0);
      assert(offsets[j].y >= 0);
      if(offsets[j].rotated){
         SetRect(&rc, offsets[j].x, offsets[j].y, rect_infos[rect_indices[j]].lm_size_y,
            rect_infos[rect_indices[j]].lm_size_x);
      }else{
         SetRect(&rc, offsets[j].x, offsets[j].y, rect_infos[rect_indices[j]].lm_size_x,
            rect_infos[rect_indices[j]].lm_size_y);
      }
      assert(rc.left >= 0);
      assert(rc.top >= 0);
      assert(rc.right >= 0);
      assert(rc.bottom >= 0);
      m_AddRectToRectList(&tb, &rc);
      rc.right += rc.left;
      rc.bottom += rc.top;
      assert(texture);
      texture->Fill(&rc, 0xffffffff, 0);
   }
   bool found = false;
   for(i = 0; i < curr_txt_blocks.size(); i++){
      assert(i >= 0);
      assert(i < curr_txt_blocks.size());
      if(curr_txt_blocks[i].rect_area >= tb.rect_area){
         assert(i >= 0);
         assert(i < curr_txt_blocks.size());
         curr_txt_blocks.insert(i, tb);
         found = true;
         break;
      }
   }
   if(!found){
      assert(tb.texture == texture);
      assert(i == curr_txt_blocks.size());
      assert(i >= 0);
      assert(tb.first_rect);
      assert(tb.last_rect);
      assert(tb.rect_area >= 0);
      curr_txt_blocks.push_back(tb);
   }
}

//----------------------------

// LS3DF 0x1005da90
bool LightMap::m_AddRectToRectList(TEXBL_STRUCT *tb, RECT *rc){
   if(rc->right >= 3 && rc->bottom >= 3){
      int area = rc->bottom * rc->right;
      tb->rect_area += area;
      if(!tb->first_rect){
         tb->first_rect = new RECT_STRUCT;
         if(!tb->first_rect)
            return false;
         tb->last_rect = tb->first_rect;
         tb->last_rect->prev = NULL;
         tb->last_rect->next = NULL;
         CopyRect(&tb->last_rect->rc, rc);
         tb->last_rect->area = area;
         return true;
      }
      RECT_STRUCT *rs = new RECT_STRUCT;
      if(!rs)
         return false;
      CopyRect(&rs->rc, rc);
      rs->area = area;
                              //insert before the first larger or equal rectangle
      for(RECT_STRUCT *p = tb->first_rect; p; p = p->next){
         if(p->area >= area){
            rs->prev = p->prev;
            rs->next = p;
            if(!p->prev)
               tb->first_rect = rs;
            else
               p->prev->next = rs;
            p->prev = rs;
            return true;
         }
      }
      rs->prev = tb->last_rect;
      rs->next = NULL;
      tb->last_rect->next = rs;
      tb->last_rect = rs;
      return true;
   }
   tb->small_area += rc->bottom * rc->right;
   return true;
}

//----------------------------

// LS3DF 0x1005dbb0
bool LightMap::m_ReplaceRectFromRectList(TEXBL_STRUCT *tb, RECT_STRUCT *rs){
                              //unlink rs
   if(rs->prev)
      rs->prev->next = rs->next;
   else
      tb->first_rect = rs->next;
   if(rs->next)
      rs->next->prev = rs->prev;
   else
      tb->last_rect = rs->prev;

   if(rs->rc.right >= 3 && rs->rc.bottom >= 3){
      int area = rs->area;
      tb->rect_area += area;
                              //insert before the first larger or equal rectangle
      for(RECT_STRUCT *p = tb->first_rect; p; p = p->next){
         if(p->area >= area){
            rs->prev = p->prev;
            rs->next = p;
            if(!p->prev)
               tb->first_rect = rs;
            else
               p->prev->next = rs;
            p->prev = rs;
            return true;
         }
      }
      if(!tb->first_rect){
         tb->first_rect = rs;
         tb->last_rect = rs;
         rs->prev = NULL;
         tb->last_rect->next = NULL;
         return true;
      }
      rs->prev = tb->last_rect;
      rs->next = NULL;
      tb->last_rect->next = rs;
      tb->last_rect = rs;
      return true;
   }
   tb->small_area += rs->area;
   delete rs;
   return true;
}

//----------------------------

// LS3DF 0x1005dca0
bool LightMap::m_DuplicateRectList(TEXBL_STRUCT *src, TEXBL_STRUCT *dst){
   for(RECT_STRUCT *rs = src->first_rect; rs; rs = rs->next){
      if(!dst->first_rect){
         dst->first_rect = new RECT_STRUCT;
         if(!dst->first_rect)
            return false;
         dst->last_rect = dst->first_rect;
         dst->last_rect->prev = NULL;
         dst->last_rect->next = NULL;
      }else{
         dst->last_rect->next = new RECT_STRUCT;
         if(!dst->last_rect->next)
            return false;
         dst->last_rect->next->prev = dst->last_rect;
         dst->last_rect->next->next = NULL;
         dst->last_rect = dst->last_rect->next;
      }
      CopyRect(&dst->last_rect->rc, &rs->rc);
      dst->last_rect->area = rs->area;
   }
   return true;
}

//----------------------------

inline void LightMap::m_RemoveRectFromRectList(TEXBL_STRUCT *tb, RECT_STRUCT *rs){

   tb->rect_area -= rs->area;
   if(rs->prev)
      rs->prev->next = rs->next;
   else
      tb->first_rect = rs->next;
   if(rs->next)
      rs->next->prev = rs->prev;
   else
      tb->last_rect = rs->prev;
   delete rs;
}

//----------------------------

// LS3DF 0x1005dd40
ADDTEX_RESULT LightMap::m_AddTexture(TEXBL_STRUCT *tb, RECTANGLE_INFO *ri){

   int size_y = ri->lm_size_y;
   int size_x = ri->lm_size_x;
   if(!tb->first_rect){
                              //empty block: one free rectangle of the whole texture
      RECT rc;
      rc.left = 0;
      rc.top = 0;
      rc.right = tb->size_x;
      rc.bottom = tb->size_y;
      m_AddRectToRectList(tb, &rc);
   }
                              //the rectangles store x, y, width, height; the smallest one that fits is used
   RECT_STRUCT *rs;
   int num_ways;
   bool rotated = false;
   OFFSET_STRUCT os;
   for(rs = tb->first_rect; rs; rs = rs->next){
      if(rs->rc.right >= size_x && rs->rc.bottom >= size_y){
                              //fits; rotated is better when it fills the width or the height exactly
         if(rs->rc.bottom >= size_x && (rs->rc.right == size_y || (rs->rc.bottom == size_x && rs->rc.right >= size_y))){
            rotated = true;
            break;
         }
         num_ways = (rs->rc.bottom >= size_x && rs->rc.right >= size_y) ? 2 : 1;
         break;
      }
      if(rs->rc.bottom >= size_x && rs->rc.right >= size_y){
         rotated = true;
         break;
      }
   }
   if(!rs)
      return ADDTEX_NO_ROOM;
   if(rotated){
                              //fits rotated
      os.x = rs->rc.left;
      os.y = rs->rc.top;
      os.rotated = true;
      tb->offsets.push_back(os);
      if(rs->rc.right == size_y && rs->rc.bottom == size_x){
         m_RemoveRectFromRectList(tb, rs);
         return ADDTEX_OK;
      }
      tb->rect_area -= rs->area;
      if(rs->rc.right == size_y){
         rs->rc.top += size_x;
         rs->rc.bottom -= size_x;
         rs->area = rs->rc.bottom * rs->rc.right;
         m_ReplaceRectFromRectList(tb, rs);
         return ADDTEX_OK;
      }
      if(rs->rc.bottom == size_x){
         rs->rc.left += size_y;
         rs->rc.right -= size_y;
         rs->area = rs->rc.bottom * rs->rc.right;
         m_ReplaceRectFromRectList(tb, rs);
         return ADDTEX_OK;
      }
      int area_below = (rs->rc.bottom - size_x) * rs->rc.right;
      int area_right = (rs->rc.right - size_y) * rs->rc.bottom;
      int max_area = max(area_below, area_right);
      RECT rc = rs->rc;
      rc.top += size_x;
      rs->rc.left += size_y;
      if(max_area == area_below){
         rc.bottom -= size_x;
         rs->rc.right -= size_y;
         rc.right = size_y;
      }else{
         rc.bottom -= size_x;
         rs->rc.right -= size_y;
         rs->rc.bottom = size_x;
      }
      rs->area = rs->rc.bottom * rs->rc.right;
      m_ReplaceRectFromRectList(tb, rs);
      m_AddRectToRectList(tb, &rc);
   }else{
                              //fits normally
      os.x = rs->rc.left;
      os.y = rs->rc.top;
      os.rotated = false;
      tb->offsets.push_back(os);
      if(rs->rc.right == size_x && rs->rc.bottom == size_y){
         m_RemoveRectFromRectList(tb, rs);
         return ADDTEX_OK;
      }
      tb->rect_area -= rs->area;
      if(rs->rc.right == size_x){
         rs->rc.top += size_y;
         rs->rc.bottom -= size_y;
         rs->area = rs->rc.bottom * rs->rc.right;
         m_ReplaceRectFromRectList(tb, rs);
         return ADDTEX_OK;
      }
      if(rs->rc.bottom == size_y){
         rs->rc.left += size_x;
         rs->rc.right -= size_x;
         rs->area = rs->rc.bottom * rs->rc.right;
         m_ReplaceRectFromRectList(tb, rs);
         return ADDTEX_OK;
      }
                              //split the rest into two rectangles, keep the largest piece whole
      int area_right = (rs->rc.right - size_x) * rs->rc.bottom;
      int area_below = (rs->rc.bottom - size_y) * rs->rc.right;
      int area_below_rot = (rs->rc.bottom - size_x) * rs->rc.right;
      int max_area = max(area_right, max(area_below, max(area_below_rot, (rs->rc.right - size_y) * rs->rc.bottom)));
      RECT rc;
      if(num_ways == 1 || max_area == area_right || max_area == area_below){
         rc = rs->rc;
         rc.top += size_y;
         rs->rc.left += size_x;
         if(max_area == area_right){
            rc.bottom -= size_y;
            rc.right = size_x;
            rs->rc.right -= size_x;
         }else{
            rc.bottom -= size_y;
            rs->rc.bottom = size_y;
            rs->rc.right -= size_x;
         }
      }else{
                              //rotated leaves the largest piece
         rc = rs->rc;
         rc.top += size_x;
         rs->rc.left += size_y;
         if(max_area == area_below_rot){
            rc.bottom -= size_x;
            rc.right = size_y;
            rs->rc.right -= size_y;
            tb->offsets.pop_back();
         }else{
            rc.bottom -= size_x;
            rs->rc.bottom = size_x;
            rs->rc.right -= size_y;
            tb->offsets.pop_back();
         }
         os.rotated = true;
         tb->offsets.push_back(os);
      }
      rs->area = rs->rc.bottom * rs->rc.right;
      m_ReplaceRectFromRectList(tb, rs);
      m_AddRectToRectList(tb, &rc);
   }
   return ADDTEX_OK;
}
//----------------------------

                              //inlined in LS3DF (no copy left after linking)
void LightMap::m_FillLineWord(unsigned short **src, unsigned short **dst, int num, unsigned int dst_pitch){

   for(int i = 0; i < num; i++){
      **dst = **src;
      *dst += dst_pitch;
      ++*src;
   }
}

//----------------------------

                              //invented, never compiled: front-end (IL) size before this place, so that the
                              // header initializer (zero_vec) comes after m_FillLineRGB as in LS3DF (docs/layout-matching.md, "padding")
static void LayoutPad(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
}

//----------------------------
// LS3DF 0x1005e330
void LightMap::m_FillLineRGB(unsigned char **src, unsigned char **dst, int num, unsigned int dst_pitch){

   for(int i = 0; i < num; i++){
      unsigned char r = (*src)[0], g = (*src)[1], b = (*src)[2];
      (*dst)[0] = b;
      (*dst)[1] = g;
      (*dst)[2] = r;
      *dst += dst_pitch;
      *src += 3;
   }
}

//----------------------------

                              //inlined in LS3DF (no copy left after linking)
void LightMap::m_FillLineRGB(unsigned char **src, unsigned char **dst_r, unsigned char **dst_g,
   unsigned char **dst_b, int num, unsigned int dst_pitch){

   for(int i = 0; i < num; i++){
      unsigned char r = (*src)[0], g = (*src)[1], b = (*src)[2];
      **dst_r = r;
      **dst_g = g;
      **dst_b = b;
      *dst_r += dst_pitch;
      *dst_g += dst_pitch;
      *dst_b += dst_pitch;
      *src += 3;
   }
}

//----------------------------

// LS3DF 0x1005e3a0
bool LightMap::m_Resize(RECTANGLE_INFO *ri, int size_x, int size_y, unsigned char **dst){

   pGlobalIGraph->ResizeImage(ri->size_x, ri->size_y, ri->size_x * 3, ri->data, size_x, size_y, size_x * 3, dst,
      3, 1);
   return true;
}

//----------------------------

// LS3DF 0x1005e3f0
bool LightMap::m_CreateLM(unsigned short *indices, RECTANGLE_INFO *ri, int num_indices, unsigned int *lm_memory){

   rect_indices.reset();
   total_area = 0;
   rect_infos = ri;
                              //sort the rectangles by area, largest first (u = 0: not taken yet)
   for(;;){
      int max_area = 0;
      unsigned short max_index = 0;
      for(unsigned short i = 0; i < num_indices; i++){
         unsigned short index = indices[i];
         int area = ri[index].area;
         if(ri[index].u == 0.0f && area >= max_area){
            max_area = area;
            max_index = index;
         }
      }
      if(max_area <= 0)
         break;
      ri[max_index].u = 666.0f;
      rect_indices.push_back(max_index);
   }
   unsigned short i;
   for(i = 0; i < rect_indices.size(); i++)
      total_area += ri[rect_indices[i]].area;
   for(i = 0; i < rect_indices.size(); i++){
      m_ConvertRGB(ri[rect_indices[i]].lm_size_x, ri[rect_indices[i]].lm_size_y, ri[rect_indices[i]].data,
         &ri[rect_indices[i]].lm_data);
   }
                              //find an existing texture block with room for all rectangles
   TEXBL_STRUCT tb;
   TEXBL_STRUCT *best = NULL;
   for(int block_i = 0; block_i < curr_txt_blocks.size(); block_i++){
      if(total_area > curr_txt_blocks[block_i].rect_area)
         continue;
      memcpy(&tb, &curr_txt_blocks[block_i], sizeof(tb));
      tb.first_rect = NULL;
      tb.last_rect = NULL;
      if(!m_DuplicateRectList(&curr_txt_blocks[block_i], &tb))
         return false;
      bool failed = false;
      for(unsigned short j = 0; j < rect_indices.size(); j++){
         if(tb.rect_area < ri[rect_indices[j]].area){
            m_EraseRectList(&tb);
            failed = true;
            break;
         }
         ADDTEX_RESULT result = m_AddTexture(&tb, &ri[rect_indices[j]]);
         if(result == ADDTEX_ERROR){
            m_EraseRectList(&tb);
            return false;
         }
         if(result == ADDTEX_NO_ROOM){
            m_EraseRectList(&tb);
            j = (unsigned short)rect_indices.size();
            failed = true;
         }
      }
      if(failed)
         continue;
                              //tb replaces the block; it is sorted into the list again at the end
      m_EraseRectList(&curr_txt_blocks[block_i]);
      curr_txt_blocks.remove(block_i);
      best = &tb;
      break;
   }
                              //no room: try new textures of all sizes, take the one with the least free area
   C_list<TEXBL_STRUCT> new_blocks(3);
   unsigned int max_size_y = min(m_MaxTextureHeight, 512);
   unsigned int max_size_x = min(m_MaxTextureWidth, 512);
   if(!best){
      for(;;){
         for(int size_y = 128; size_y <= (int)max_size_y; size_y <<= 1){
            for(int size_x = 128; size_x <= (int)max_size_x; size_x <<= 1){
               if(total_area > size_x * size_y)
                  continue;
               TEXBL_STRUCT new_tb;
               new_tb.size_y = size_y;
               new_tb.first_rect = NULL;
               new_tb.last_rect = NULL;
               new_tb.size_x = size_x;
               new_tb.rect_area = 0;
               new_tb.small_area = 0;
               new_tb.texture = NULL;
               bool failed = false;
               for(unsigned short j = 0; j < rect_indices.size(); j++){
                  ADDTEX_RESULT result = m_AddTexture(&new_tb, &ri[rect_indices[j]]);
                  if(result == ADDTEX_ERROR)
                     return false;
                  if(result == ADDTEX_NO_ROOM){
                     m_EraseRectList(&new_tb);
                     j = (unsigned short)rect_indices.size();
                     failed = true;
                  }
               }
               if(!failed)
                  new_blocks.push_back(new_tb);
            }
         }
         for(i = 0; i < new_blocks.size(); i++){
            if(best && new_blocks[i].rect_area >= best->rect_area)
               m_EraseRectList(&new_blocks[i]);
            else{
               if(best)
                  m_EraseRectList(best);
               best = &new_blocks[i];
            }
         }
         if(best)
            break;
                              //nothing fits: make the lightmaps 4 times smaller (not below 4 x 4)
         dbgPrintf("m_CreateLM() - !! NEVESLO !! => zmensuji %i LM na ctvrtinu.", rect_indices.size());
         int old_total_area = total_area;
         for(int j = 0; j < rect_indices.size(); j++){
            if(ri[rect_indices[j]].lm_size_x < 4 || ri[rect_indices[j]].lm_size_y < 4)
               continue;
            RECTANGLE_INFO *rect = &ri[rect_indices[j]];
            total_area -= rect->area;
            unsigned short new_size_x = (rect->lm_size_x >> 1) < 4 ? 4 : rect->lm_size_x >> 1;
            unsigned short new_size_y = (rect->lm_size_y >> 1) < 4 ? 4 : rect->lm_size_y >> 1;
            unsigned char *resized = NULL;
            m_Resize(rect, new_size_x, new_size_y, &resized);
            rect->area = new_size_y * new_size_x;
            rect->lm_size_x = new_size_x;
            rect->lm_size_y = new_size_y;
            total_area += new_size_y * new_size_x;
            delete rect->lm_data;
            rect->lm_data = NULL;
            m_ConvertRGB(rect->lm_size_x, rect->lm_size_y, resized, &rect->lm_data);
            delete resized;
         }
         if(total_area == old_total_area){
            dbgPrintf("LightMap::m_CreateLM() - ERROR!! There are no LMs for RESIZE !!");
            return false;
         }
      }
   }
                              //the texture of the block, or a new one
   if(!best->texture){
      texture = pGlobalIGraph->CreateITexture();
      if(!texture){
         m_EraseRectList(best);
         return false;
      }
      if(renderState[RS_LMTRUECOLOR] && m_TrueColorTexturePixelFormat){
         if(texture->Create(NULL, NULL, ITC_UNKNOWN_80000 | ITC_EMPTY | ITC_TRUECOLOR, best->size_x, best->size_y, 0)
            < I3D_OK){
            m_EraseRectList(best);
            return false;
         }
      }else{
         if(texture->Create(NULL, NULL, ITC_UNKNOWN_80000 | ITC_EMPTY | ITC_COLORKEY, best->size_x, best->size_y, 0)
            < I3D_OK){
            m_EraseRectList(best);
            return false;
         }
      }
   }else{
      texture = best->texture;
      texture->AddRef();
   }
   switch(texture->format){
   case D3DFMT_A8R8G8B8:
   case D3DFMT_X8R8G8B8:
      *lm_memory += total_area * 4;
      break;
   case D3DFMT_R8G8B8:
   case D3DFMT_L8:
      *lm_memory += total_area * 3;
      break;
   case D3DFMT_R5G6B5:
   case D3DFMT_X1R5G5B5:
   case D3DFMT_A1R5G5B5:
      *lm_memory += total_area * 2;
      break;
   }
   if(!best->texture)
      FillRect(NULL, texture, 0xffffffff);
   unsigned int pitch;
   unsigned char *bits = (unsigned char*)texture->Lock(NULL, pitch, 0);
   if(!bits){
      m_EraseRectList(best);
      return false;
   }
                              //copy the rectangles into the texture
   for(i = 0; i < rect_indices.size(); i++){
      RECTANGLE_INFO &rect = ri[rect_indices[i]];
      OFFSET_STRUCT os = best->offsets[i];
      int x = os.x, y = os.y;
      bool rotated = os.rotated;
      switch(texture->format){
      case D3DFMT_R5G6B5:
      case D3DFMT_X1R5G5B5:
      case D3DFMT_A1R5G5B5:
         {
            unsigned short *src = (unsigned short*)rect.lm_data;
            unsigned int pitch16 = pitch / 2;
            unsigned short *dst = (unsigned short*)bits + pitch16 * y + x;
            int skip;
            if(rect.lm_size_x == LM_COLOR_RECT_SIZE && rect.lm_size_y == LM_COLOR_RECT_SIZE){
               skip = pitch16 - LM_COLOR_RECT_SIZE;
               rect.u = (float)x / (float)best->size_x;
               rect.v = (float)y / (float)best->size_y;
               unsigned int color = (unsigned int)rect.data;
               unsigned char r = (unsigned char)(color >> 16), g = (unsigned char)(color >> 8),
                  b = (unsigned char)color;
               unsigned short pixel = texture->format == D3DFMT_R5G6B5 ? RGB_TO_565(r, g, b) :
                  RGB_TO_1555(r, g, b);
               for(int row = LM_COLOR_RECT_SIZE; row; row--){
                  for(int col = LM_COLOR_RECT_SIZE; col; col--)
                     *dst++ = pixel;
                  dst += skip;
               }
            }else if(rotated){
               rect.u = (float)x / (float)best->size_x + LM_RECT_ROTATED_U;
               rect.v = (float)y / (float)best->size_y;
                                       //the lines go down the columns
               for(int row = 0; row < rect.lm_size_y; row++){
                  unsigned short *column = dst;
                  m_FillLineWord(&src, &column, rect.lm_size_x, pitch / 2);
                  dst++;
               }
            }else{
               skip = pitch16 - rect.lm_size_x;
               rect.u = (float)x / (float)best->size_x;
               rect.v = (float)y / (float)best->size_y;
               for(int row = 0; row < rect.lm_size_y; row++){
                  m_FillLineWord(&src, &dst, rect.lm_size_x, 1);
                  dst += skip;
               }
            }
         }
         break;
      case D3DFMT_A8R8G8B8:
      case D3DFMT_X8R8G8B8:
         {
            unsigned char *src = (unsigned char*)rect.lm_data;
            unsigned char *dst = bits + y * pitch + x * 4;
            if(rect.lm_size_x == LM_COLOR_RECT_SIZE && rect.lm_size_y == LM_COLOR_RECT_SIZE){
               int skip = pitch - LM_COLOR_RECT_SIZE * 4;
               rect.u = (float)x / (float)best->size_x;
               rect.v = (float)y / (float)best->size_y;
               unsigned int color = (unsigned int)rect.data;
               unsigned char r = (unsigned char)(color >> 16), g = (unsigned char)(color >> 8),
                  b = (unsigned char)color;
               for(int row = LM_COLOR_RECT_SIZE; row; row--){
                  for(int col = LM_COLOR_RECT_SIZE; col; col--){
                     *dst++ = b;
                     *dst++ = g;
                     *dst++ = r;
                     dst++;
                  }
                  dst += skip;
               }
            }else if(rotated){
               rect.u = (float)x / (float)best->size_x + LM_RECT_ROTATED_U;
               rect.v = (float)y / (float)best->size_y;
               for(int row = 0; row < rect.lm_size_y; row++){
                  unsigned char *column = dst;
                  m_FillLineRGB(&src, &column, rect.lm_size_x, pitch);
                  dst += 4;
               }
            }else{
               int skip = pitch - rect.lm_size_x * 4;
               rect.u = (float)x / (float)best->size_x;
               rect.v = (float)y / (float)best->size_y;
               for(int row = 0; row < rect.lm_size_y; row++){
                  m_FillLineRGB(&src, &dst, rect.lm_size_x, 4);
                  dst += skip;
               }
            }
         }
         break;
      case D3DFMT_L8:
         {
                                       //three planes of size_x * size_y bytes: R, G, B
            unsigned char *src = (unsigned char*)rect.lm_data;
            unsigned char *dst_r = bits + texture->SizeX1() * y + x;
            unsigned char *dst_g = dst_r + texture->SizeX1() * texture->SizeY1();
            unsigned char *dst_b = dst_r + texture->SizeX1() * texture->SizeY1() * 2;
            int skip;
            if(rect.lm_size_x == LM_COLOR_RECT_SIZE && rect.lm_size_y == LM_COLOR_RECT_SIZE){
               skip = best->size_x - LM_COLOR_RECT_SIZE;
               rect.u = (float)x / (float)best->size_x;
               rect.v = (float)y / (float)best->size_y;
               unsigned int color = (unsigned int)rect.data;
               unsigned char r = (unsigned char)(color >> 16), g = (unsigned char)(color >> 8),
                  b = (unsigned char)color;
               for(int row = LM_COLOR_RECT_SIZE; row; row--){
                  for(int col = LM_COLOR_RECT_SIZE; col; col--){
                     *dst_r++ = r;
                     *dst_g++ = g;
                     *dst_b++ = b;
                  }
                  dst_r += skip;
                  dst_g += skip;
                  dst_b += skip;
               }
            }else if(rotated){
               rect.u = (float)x / (float)best->size_x + LM_RECT_ROTATED_U;
               rect.v = (float)y / (float)best->size_y;
               for(int row = 0; row < rect.lm_size_y; row++){
                  unsigned char *col_r = dst_r, *col_g = dst_g, *col_b = dst_b;
                  m_FillLineRGB(&src, &col_r, &col_g, &col_b, rect.lm_size_x, texture->size_x);
                  dst_r++;
                  dst_g++;
                  dst_b++;
               }
            }else{
               rect.u = (float)x / (float)best->size_x;
               rect.v = (float)y / (float)best->size_y;
               skip = best->size_x - rect.lm_size_x;
               for(int row = 0; row < rect.lm_size_y; row++){
                  m_FillLineRGB(&src, &dst_r, &dst_g, &dst_b, rect.lm_size_x, 1);
                  dst_r += skip;
                  dst_g += skip;
                  dst_b += skip;
               }
            }
         }
         break;
      }
   }
   texture->Unlock();
   if(!best->texture){
      pI3DDriver->lm_textures.push_back(texture);
      pI3DDriver->m_RecomputeUsedVRAM();
      best->texture = texture;
   }
   for(i = 0; i < best->offsets.size(); i++)
      offsets.push_back(best->offsets[i]);
   best->offsets.clear();
                              //sort the block into the list by its free area
   bool inserted = false;
   for(i = 0; i < curr_txt_blocks.size(); i++){
      if(curr_txt_blocks[i].rect_area >= best->rect_area){
         curr_txt_blocks.insert(i, *best);
         inserted = true;
         break;
      }
   }
   if(!inserted)
      curr_txt_blocks.push_back(*best);
                              //free the pixels, except the color of 3 x 3 rectangles
   for(i = 0; i < rect_indices.size(); i++){
      if(ri[rect_indices[i]].area > LM_COLOR_RECT_SIZE * LM_COLOR_RECT_SIZE){
         delete ri[rect_indices[i]].data;
         ri[rect_indices[i]].data = NULL;
         delete ri[rect_indices[i]].lm_data;
         ri[rect_indices[i]].lm_data = NULL;
      }
   }
   texture->d3d_texture->AddDirtyRect(NULL);
   return true;
}

//----------------------------
