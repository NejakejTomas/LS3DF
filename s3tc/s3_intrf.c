// S3TC interface (s3tc.lib, S3 Inc.; compiled into LS3DF.dll). Built with VC6 SP3, /O2 (see Project\build.ps1).
// LS3DF links only S3TCencode and S3TCencodeEx of this file. The names of locals are guesses.

#include <windows.h>
#include <math.h>
#include <string.h>
#include "S3_quant.h"
#include "s3_intrf.h"

static unsigned long alpha_reference; //0..255, set by S3TCsetAlphaReference (not linked into LS3DF)

// LS3DF 0x100813e0
int __cdecl S3TCencode(DDSURFACEDESC *src, PALETTEENTRY *pal, DDSURFACEDESC *dst, void *bits, unsigned long type,
   float *weights){

   return S3TCencodeEx(src, pal, dst, bits, type, weights, NULL, NULL, NULL);
}

//not 100%: register and stack slot choice differ in the explicit alpha loop and the color block tail (we are
// 16 bytes longer); same logic. See docs/codegen.md, "Open problems"
// LS3DF 0x10081410
int __cdecl S3TCencodeEx(DDSURFACEDESC *src, PALETTEENTRY *pal, DDSURFACEDESC *dst, void *bits, unsigned long type,
   float *weights, int (__cdecl *callback)(float percent, void *user1, void *user2), void *user1, void *user2){

   struct S_rgb_block rgb;
   struct S_alpha_block alpha;
   int map[MAX_BLOCK_POINTS]; //point index of each pixel of the block, -1 = no point
   int shift[3], alpha_shift;
   unsigned long *masks;
   unsigned long mask, bpp, rgb_mode, threshold, pixel, value, max, index_bits, alpha_bits;
   unsigned short colors[2], color, explicit_bits;
   unsigned char *row, *block, *p, *out;
   PALETTEENTRY *entry;
   double *point;
   float progress, step;
   int x, y, i, j, k, c, rows, cols, index, swapped;

   dst->dwFlags = DDSD_HEIGHT | DDSD_WIDTH | DDSD_LPSURFACE | DDSD_PIXELFORMAT;
   dst->dwWidth = src->dwWidth;
   dst->dwHeight = src->dwHeight;
   dst->lpSurface = bits;
   dst->ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
   dst->ddpfPixelFormat.dwFlags = DDPF_FOURCC;
   dst->ddpfPixelFormat.dwRGBBitCount = type;
   dst->ddpfPixelFormat.dwFourCC = 0x12345678;

   progress = 0.0f;
   bpp = (src->ddpfPixelFormat.dwRGBBitCount + 7) / 8;
   masks = &src->ddpfPixelFormat.dwRBitMask;
   for(c = 0; c < 3; c++){
      mask = masks[c];
      for(i = 0; !(mask & 1); i++)
         mask >>= 1;
      shift[c] = i;
   }
   mask = src->ddpfPixelFormat.dwRGBAlphaBitMask;
   alpha_shift = 0;
   while(!(mask & 1)){
      mask >>= 1;
      alpha_shift++;
   }
   rgb_mode = type & S3TC_ENCODE_RGB_MASK;
   if(rgb_mode == S3TC_ENCODE_RGB_ALPHA_COMPARE)
      threshold = ((src->ddpfPixelFormat.dwRGBAlphaBitMask >> alpha_shift) * alpha_reference / 255) << alpha_shift;
   if(callback)
      step = 100.0f / ((src->dwHeight / 4) * (src->dwWidth / 4));

   out = (unsigned char*)bits;
   row = (unsigned char*)src->lpSurface;
   for(y = 0; y < (int)src->dwHeight; y += 4, row += src->lPitch * 4){
      rows = min(src->dwHeight - y, 4);
      block = row;
      for(x = 0; x < (int)src->dwWidth; x += 4, block += bpp * 4){
         for(c = 0; c < 3; c++)
            rgb.weights[c] = weights[c];
         cols = min(src->dwWidth - x, 4);
         rgb.num_points = 0;
                              //alpha block
         switch(type & S3TC_ENCODE_ALPHA_MASK){
         case S3TC_ENCODE_ALPHA_EXPLICIT:
            p = block;
            for(i = 0; i < 4; i++, p += src->lPitch - bpp * 4){
               if(!(i < rows))
                  *(unsigned short*)out = 0;
               else{
                  for(j = 0; j < 4; p += bpp, j++){
                     if(j < cols){
                        value = (src->ddpfPixelFormat.dwRGBAlphaBitMask & *(unsigned long*)p) >> alpha_shift;
                        max = src->ddpfPixelFormat.dwRGBAlphaBitMask >> alpha_shift;
                        explicit_bits = (explicit_bits >> 4) | ((int)floor((float)((double)value / max) * 15.0f + 0.5f) << 12);
                     }else
                        explicit_bits >>= 4;
                  }
                  *(unsigned short*)out = explicit_bits;
               }
               out += 2;
            }
            break;

         case S3TC_ENCODE_ALPHA_INTERPOLATED:
            p = block;
            alpha.num_points = 0;
            k = 0;
            for(i = 0; i < 4; i++, p += src->lPitch - bpp * 4){
               for(j = 0; j < 4; j++, p += bpp){
                  if(j < cols && i < rows){
                     value = (src->ddpfPixelFormat.dwRGBAlphaBitMask & *(unsigned long*)p) >> alpha_shift;
                     max = src->ddpfPixelFormat.dwRGBAlphaBitMask >> alpha_shift;
                     map[k++] = alpha.num_points;
                     alpha.values[alpha.num_points++] = (value == max) ? 1.0f : (float)((double)value / max);
                  }else
                     map[k++] = -1;
               }
            }
            alpha.zero_special = 0;
            alpha.one_special = 0;
            if(!alpha.num_points)
               alpha.ends[0] = alpha.ends[1] = 0;
            else
               CodeAlphaBlock(&alpha);
            if(alpha.ends[0] == alpha.ends[1]){
                              //equal ends: make them differ, use the 6 level mode with all indices 0
               if(alpha.ends[0] == 255)
                  alpha.ends[1]--;
               else
                  alpha.ends[1]++;
               for(k = 0; k < alpha.num_points; k++)
                  alpha.indices[k] = 0;
               alpha.mode = 6;
            }
                              //the order of the ends selects the mode: ends[0] > ends[1] = 8 levels
            if((alpha.ends[0] > alpha.ends[1]) == (alpha.mode == 6)){
               swapped = 1;
               index = alpha.ends[0];
               alpha.ends[0] = alpha.ends[1];
               alpha.ends[1] = index;
            }else
               swapped = 0;
            for(k = 0; k < 2; k++)
               *out++ = (unsigned char)alpha.ends[k];
                              //16 3-bit indices, written in 2 parts of 24 bits
            memset(out, 0, 6);
            alpha_bits = 0;
            k = 0;
            for(i = 0; i < 4; i++){
               for(j = 0; j < 4; j++){
                  alpha_bits >>= 3;
                  if(map[k] >= 0){
                     index = alpha.indices[map[k]];
                     if(swapped){
                        if(alpha.mode == 8)
                           index = (index > 1) ? 9 - index : !index;
                        else
                        if(alpha.mode == 6 && index <= 5)
                           index = (index > 1) ? 7 - index : !index;
                     }
                     alpha_bits |= index << 21;
                  }
                  k++;
               }
               if(i & 1){
                  *(unsigned long*)out |= alpha_bits;
                  out += 3;
                  alpha_bits = 0;
               }
            }
            break;
         }
                              //color points
         if(pal){
            p = block;
            switch(rgb_mode){
            case S3TC_ENCODE_RGB_FULL:
               k = 0;
               for(i = 0; i < 4; i++, p += src->lPitch - 4){
                  for(j = 0; j < 4; j++, p++){
                     if(j < cols && i < rows){
                        entry = &pal[*p];
                        map[k++] = rgb.num_points;
                        point = rgb.points[rgb.num_points++];
                        *point++ = entry->peRed * (1.0 / 255.0);
                        *point++ = entry->peGreen * (1.0 / 255.0);
                        *point = entry->peBlue * (1.0 / 255.0);
                     }else
                        map[k++] = -1;
                  }
               }
               break;

            case S3TC_ENCODE_RGB_COLOR_KEY:
               k = 0;
               for(i = 0; i < 4; i++, p += src->lPitch - 4){
                  for(j = 0; j < 4; j++, p++){
                     if(j < cols && i < rows){
                        entry = &pal[*p];
                        pixel = *(unsigned long*)entry & 0xffffff;
                        if(pixel < src->ddckCKSrcBlt.dwColorSpaceLowValue ||
                           pixel > src->ddckCKSrcBlt.dwColorSpaceHighValue){
                           map[k++] = rgb.num_points;
                           point = rgb.points[rgb.num_points++];
                           *point++ = entry->peRed * (1.0 / 255.0);
                           *point++ = entry->peGreen * (1.0 / 255.0);
                           *point = entry->peBlue * (1.0 / 255.0);
                        }else
                           map[k++] = -1;
                     }else
                        map[k++] = -1;
                  }
               }
               break;
            }
         }else{
            p = block;
            switch(rgb_mode){
            case S3TC_ENCODE_RGB_COLOR_KEY:
               k = 0;
               for(i = 0; i < 4; i++, p += src->lPitch - bpp * 4){
                  for(j = 0; j < 4; j++, p += bpp){
                     if(j < cols && i < rows){
                        pixel = (src->ddpfPixelFormat.dwRBitMask | src->ddpfPixelFormat.dwGBitMask | src->ddpfPixelFormat.dwBBitMask) &
                           *(unsigned long*)p;
                        if(pixel < src->ddckCKSrcBlt.dwColorSpaceLowValue ||
                           pixel > src->ddckCKSrcBlt.dwColorSpaceHighValue){
                           map[k++] = rgb.num_points;
                           point = rgb.points[rgb.num_points++];
                           for(c = 0; c < 3; c++)
                              point[c] = (double)((masks[c] & pixel) >> shift[c]) / (masks[c] >> shift[c]);
                        }else
                           map[k++] = -1;
                     }else
                        map[k++] = -1;
                  }
               }
               break;

            case S3TC_ENCODE_RGB_ALPHA_COMPARE:
               k = 0;
               for(i = 0; i < 4; i++, p += src->lPitch - bpp * 4){
                  for(j = 0; j < 4; j++, p += bpp){
                     if(j < cols && i < rows){
                        pixel = *(unsigned long*)p;
                        if((src->ddpfPixelFormat.dwRGBAlphaBitMask & pixel) > threshold){
                           map[k++] = rgb.num_points;
                           point = rgb.points[rgb.num_points++];
                           for(c = 0; c < 3; c++)
                              point[c] = (double)((masks[c] & pixel) >> shift[c]) / (masks[c] >> shift[c]);
                        }else
                           map[k++] = -1;
                     }else
                        map[k++] = -1;
                  }
               }
               break;

            case S3TC_ENCODE_RGB_FULL:
               k = 0;
               for(i = 0; i < 4; i++, p += src->lPitch - bpp * 4){
                  for(j = 0; j < 4; j++, p += bpp){
                     if(!(j < cols && i < rows))
                        map[k++] = -1;
                     else{
                        pixel = *(unsigned long*)p;
                        map[k++] = rgb.num_points;
                        point = rgb.points[rgb.num_points++];
                        for(c = 0; c < 3; c++)
                           point[c] = (double)((masks[c] & pixel) >> shift[c]) / (masks[c] >> shift[c]);
                     }
                  }
               }
               break;
            }
         }
                              //color block; 3 colors if some pixels are transparent
         rgb.num_colors = (rgb.num_points >= cols * rows) ? 4 : 3;
         swapped = 0;
         if(!rgb.num_points){
            for(i = 0; i < 2; i++)
               rgb.ends[i][0] = rgb.ends[i][1] = rgb.ends[i][2] = 0;
         }else
            CodeRGBBlock(&rgb);
         for(i = 0; i < 2; i++)
            colors[i] = (unsigned short)((((rgb.ends[i][0] << 6) | rgb.ends[i][1]) << 5) | rgb.ends[i][2]);
         if(colors[1] == colors[0]){
            colors[1]++;
            for(k = 0; k < rgb.num_points; k++)
               rgb.indices[k] = 0;
            rgb.out_colors = 3;
         }
                              //the order of the colors selects the mode: colors[0] > colors[1] = 4 colors
         if((colors[1] < colors[0]) == (rgb.out_colors == 3)){
            color = colors[0];
            swapped = 1;
            colors[0] = colors[1];
            colors[1] = color;
         }
         *(unsigned long*)out = *(unsigned long*)colors;
         out += 4;
         for(k = MAX_BLOCK_POINTS - 1; k >= 0; k--){
            index_bits <<= 2;
            if(map[k] < 0)
               index_bits |= 3;
            else{
               index_bits |= rgb.indices[map[k]];
               if(swapped){
                  if(rgb.out_colors == 4)
                     index_bits ^= 1;
                  else
                     index_bits ^= (~index_bits >> 1) & 1;
               }
            }
         }
         *(unsigned long*)out = index_bits;
         out += 4;

         if(callback){
            progress += step;
            if(callback(progress, user1, user2))
               return -1;
         }
      }
   }
   return 0;
}
