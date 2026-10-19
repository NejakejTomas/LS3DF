#include "I3D\lightmap.h"
#include "IGraph\IGraph.h"

//----------------------------

// LS3DF 0x1005d520
LightMap::LightMap():
   unknown_list_04(10),
   unknown_list_18(64)
{
   unknown_00 = 0;
   unknown_14 = 0;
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
