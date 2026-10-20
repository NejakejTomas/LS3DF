// Lightmap builder (LS3DF.dll, game 1.2). The file name follows LS3D's lightmap.obj.
// Only the decompiled methods are declared. Signatures from the LS3D mangled names; member names are guesses.

#ifndef __LIGHTMAP_H
#define __LIGHTMAP_H

#include "C_list.h"
#include <windows.h>

                              //rectangle of lightmap pixels (only the known fields)
struct RECTANGLE_INFO{
   short size_x, size_y;      //size of 'data'
   short lm_size_x, lm_size_y;   //+0x04, size in the lightmap texture
   int unknown_08;
   float u;                   //+0x0c, position in the lightmap texture; u >= 2 (u - 2 used): stored rotated
   float v;                   //+0x10
   unsigned char *data;       //+0x14, RGB pixels
   int unknown_18;            //size 0x1c from I3D_lit_object::UpdateLMFromRectInfos
};

                              //rectangle in a texture block's list, sorted by area (LS3D type names; member names
                              // are guesses)
struct RECT_STRUCT{
   int area;                  //width * height (right * bottom of rc)
   RECT rc;                   //+0x04
   RECT_STRUCT *prev;         //+0x14
   RECT_STRUCT *next;         //+0x18
};

                              //element of TEXBL_STRUCT::offsets (LS3D type name; size 0x0c from the C_list code,
                              // members not known)
struct OFFSET_STRUCT{
   int unknown_00;
   int unknown_04;
   int unknown_08;
};

#ifndef GHIDRA_TYPES

                              //texture block (LS3D type name; size 0x28 from C_list<TEXBL_STRUCT>); operator= is
                              // compiler-generated
// LS3DF 0x1005ffd0 TEXBL_STRUCT::operator=
struct TEXBL_STRUCT{
   short unknown_00;
   short unknown_02;
   int rect_area;             //+0x04, area of the rectangles in the list
   int small_area;            //+0x08, area of the rectangles too small for the list
   RECT_STRUCT *first_rect;   //+0x0c, smallest
   RECT_STRUCT *last_rect;    //+0x10, largest
   C_list<OFFSET_STRUCT> offsets;   //+0x14 (name is a guess)
   int unknown_24;

   TEXBL_STRUCT(): offsets(10){}
};

class ITexture;

class LightMap{
   friend class I3D_lit_object;  //UpdateLMFromRectInfos uses the texture
   ITexture *texture;         //lightmap texture (name is a guess)
   C_list<void*> unknown_list_04;
   int unknown_14;
   C_list<void*> unknown_list_18;
public:
   LightMap();

                              //add a copy of rc to the sorted list of tb (rectangles smaller than 3 x 3 are only
                              // counted); false = out of memory
   bool m_AddRectToRectList(TEXBL_STRUCT *tb, RECT *rc);

                              //move rs (taken out of the list of tb) to its new place in the sorted list;
                              // a rectangle smaller than 3 x 3 is only counted and deleted; returns true
   bool m_ReplaceRectFromRectList(TEXBL_STRUCT *tb, RECT_STRUCT *rs);

                              //append copies of the rectangles of src to the list of dst; false = out of memory
   bool m_DuplicateRectList(TEXBL_STRUCT *src, TEXBL_STRUCT *dst);

                              //copy 'num' RGB pixels from *src to *dst (swapping R and B), *src moves by 3 bytes,
                              // *dst by 'dst_pitch'
   void m_FillLineRGB(unsigned char **src, unsigned char **dst, int num, unsigned int dst_pitch);

                              //resize the pixels of 'ri' to size_x * size_y into *dst
   bool m_Resize(RECTANGLE_INFO *ri, int size_x, int size_y, unsigned char **dst);
};

#endif   //!GHIDRA_TYPES

#endif
