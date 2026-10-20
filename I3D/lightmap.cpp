#include "I3D\lightmap.h"
#include "IGraph\IGraph.h"

//----------------------------

// LS3DF 0x1005d520
LightMap::LightMap():
   unknown_list_04(10),
   unknown_list_18(64)
{
   texture = NULL;
   unknown_14 = 0;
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

// LS3DF 0x1005e3a0
bool LightMap::m_Resize(RECTANGLE_INFO *ri, int size_x, int size_y, unsigned char **dst){

   pGlobalIGraph->ResizeImage(ri->size_x, ri->size_y, ri->size_x * 3, ri->data, size_x, size_y, size_x * 3, dst,
      3, 1);
   return true;
}

//----------------------------
