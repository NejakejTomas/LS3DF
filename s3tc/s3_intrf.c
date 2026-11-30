// S3TC interface (s3tc.lib, S3 Inc.; compiled into LS3DF.dll). Built with VC6 SP3, /O2 (see Project\build.ps1).
// LS3DF links only S3TCencode and S3TCencodeEx of this file. Names: S3's s3_intrf.h and s3tc.lib (docs/references.md,
// "s3tc"); the names of the locals are ours.

#include <windows.h>
#include <math.h>
#include <string.h>
#include "S3_quant.h"
#include "s3_intrf.h"

static unsigned long nAlphaRef;  //0..255, set by S3TCsetAlphaReference (not linked into LS3DF)

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadS3Intrf8(int a, int b){
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = LayoutIcfPadS3Intrf8(a, b);
   a = a * b + 3;
   a = a * b + 5;
   a = a * b + 7;
   a = a * b + 9;
   a = a * b + 11;
   a = a * b + 13;
   a = a * b + 15;
   a = a * b + 17;
   a = a * b + 19;
   a = a * b + 21;
   a = a * b + 23;
   a = a * b + 25;
   a = a * b + 27;
   a = a * b + 29;
   a = a * b + 31;
   a = a * b + 33;
   a = a * b + 35;
   a = a * b + 37;
   a = a * b + 39;
   a = a * b + 41;
   a = a * b + 43;
   a = a * b + 45;
   a = a * b + 47;
   a = a * b + 49;
   a = a * b + 51;
   a = a * b + 53;
   a = a * b + 55;
   a = a * b + 57;
   a = a * b + 59;
   a = a * b + 61;
   a = a * b + 63;
   a = a * b + 65;
   a = a * b + 67;
   a = a * b + 69;
   a = a * b + 71;
   a = a * b + 73;
   a = a * b + 75;
   a = a * b + 77;
   a = a * b + 79;
   a = a * b + 81;
   a = a * b + 83;
   a = a * b + 85;
   a = a * b + 87;
   a = a * b + 89;
   a = a * b + 91;
   a = a * b + 93;
   return a;
}

// LS3DF 0x100813e0
void __cdecl S3TCencode(DDSURFACEDESC *lpSrc, PALETTEENTRY *lpPal, DDSURFACEDESC *lpDest, void *lpDestBuf,
   unsigned int dwEncodeType, float *weight){

   S3TCencodeEx(lpSrc, lpPal, lpDest, lpDestBuf, dwEncodeType, weight, NULL, NULL, NULL);
}

//not 100%: 3 instructions: the order of 3 stack reloads after the channel loop of the RGB_FULL case (registers,
// stack slots and everything else match). See docs/codegen.md, "Open problems"
// LS3DF 0x10081410
int __cdecl S3TCencodeEx(DDSURFACEDESC *lpSrc, PALETTEENTRY *lpPal, DDSURFACEDESC *lpDest, void *lpDestBuf,
   unsigned int dwEncodeType, float *weight, LP_S3TC_PROGRESS_CALLBACK lpS3TCProgressProc, LPVOID lpArg1, LPVOID lpArg2){

   struct S_rgb_block rgb;
   struct S_alpha_block alpha;
   int map[MAX_BLOCK_POINTS]; //point index of each pixel of the block, -1 = no point
   int shift[3], alpha_shift;
   unsigned long *masks;
   unsigned long mask, bpp, rgb_mode, threshold, pixel, value, max, index_bits, alpha_bits;
   unsigned short colors[2], color, explicit_bits;
   unsigned char *row, *block, *p, *out, *src;
   PALETTEENTRY *entry;
   double *point;
   float progress, step;
   int x, y, i, j, k, c, rows, cols, index, swapped, line, col;

   lpDest->dwFlags = DDSD_HEIGHT | DDSD_WIDTH | DDSD_LPSURFACE | DDSD_PIXELFORMAT;
   lpDest->dwWidth = lpSrc->dwWidth;
   lpDest->dwHeight = lpSrc->dwHeight;
   lpDest->lpSurface = lpDestBuf;
   lpDest->ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
   lpDest->ddpfPixelFormat.dwFlags = DDPF_FOURCC;
   lpDest->ddpfPixelFormat.dwRGBBitCount = dwEncodeType;
   lpDest->ddpfPixelFormat.dwFourCC = 0x12345678;

   progress = 0.0f;
   bpp = (lpSrc->ddpfPixelFormat.dwRGBBitCount + 7) / 8;
   masks = &lpSrc->ddpfPixelFormat.dwRBitMask;
   for(c = 0; c < 3; c++){
      mask = masks[c];
      for(x = 0; !(mask & 1); x++)
         mask >>= 1;
      shift[c] = x;
   }
   mask = lpSrc->ddpfPixelFormat.dwRGBAlphaBitMask;
   alpha_shift = 0;
   while(!(mask & 1)){
      mask >>= 1;
      alpha_shift++;
   }
   if((dwEncodeType & _S3TC_ENCODE_RGB_MASK) == S3TC_ENCODE_RGB_ALPHA_COMPARE)
      threshold = ((lpSrc->ddpfPixelFormat.dwRGBAlphaBitMask >> alpha_shift) * nAlphaRef / 255) << alpha_shift;
   rgb_mode = dwEncodeType & _S3TC_ENCODE_RGB_MASK;
   if(lpS3TCProgressProc)
      step = 100.0f / ((lpSrc->dwHeight / 4) * (lpSrc->dwWidth / 4));

   out = (unsigned char*)lpDestBuf;
   row = (unsigned char*)lpSrc->lpSurface;
   for(y = 0; y < (int)lpSrc->dwHeight; y += 4, row += lpSrc->lPitch * 4){
      rows = min(lpSrc->dwHeight - y, 4);
      block = row;
      for(x = 0; x < (int)lpSrc->dwWidth; x += 4, block += bpp * 4){
         for(c = 0; c < 3; c++)
            rgb.weights[c] = weight[c];
         cols = min(lpSrc->dwWidth - x, 4);
         rgb.num_points = 0;
                              //alpha block
         switch(dwEncodeType & _S3TC_ENCODE_ALPHA_MASK){
         case S3TC_ENCODE_ALPHA_INTERPOLATED:
            src = block;
            alpha.num_points = 0;
            k = 0;
            for(i = 0; i < 4; i++, src += lpSrc->lPitch - bpp * 4){
               for(j = 0; j < 4; j++, src += bpp){
                  if(j < cols && i < rows){
                     value = (lpSrc->ddpfPixelFormat.dwRGBAlphaBitMask & *(unsigned long*)src) >> alpha_shift;
                     max = lpSrc->ddpfPixelFormat.dwRGBAlphaBitMask >> alpha_shift;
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
               index = alpha.ends[0];
               alpha.ends[0] = alpha.ends[1];
               alpha.ends[1] = index;
               swapped = 1;
            }else
               swapped = 0;
            for(k = 0; k < 2; k++)
               *out++ = (unsigned char)alpha.ends[k];
                              //16 3-bit indices, written in 2 parts of 24 lpDestBuf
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

         case S3TC_ENCODE_ALPHA_EXPLICIT:
            p = block;
            for(i = 0; i < 4; i++, p += lpSrc->lPitch - bpp * 4){
               if(i < rows){
                  for(j = 0; j < 4; j++, p += bpp){
                     if(j < cols){
                        explicit_bits = (explicit_bits >> 4) | ((int)floor((float)((double)((lpSrc->ddpfPixelFormat.dwRGBAlphaBitMask & *(unsigned long*)p) >> alpha_shift) / (lpSrc->ddpfPixelFormat.dwRGBAlphaBitMask >> alpha_shift)) * 15.0f + 0.5f) << 12);
                     }else
                        explicit_bits >>= 4;
                  }
                  *(unsigned short*)out = explicit_bits;
               }else
                  *(unsigned short*)out = 0;
               out += 2;
            }
            break;
         }
                              //color points
         if(lpPal){
            p = block;
            switch(rgb_mode){
            case S3TC_ENCODE_RGB_COLOR_KEY:
               k = 0;
               for(i = 0; i < 4; i++, p += lpSrc->lPitch - 4){
                  for(j = 0; j < 4; j++, p++){
                     if(j < cols && i < rows){
                        entry = &lpPal[*p];
                        pixel = *(unsigned long*)entry & 0xffffff;
                        if(pixel < lpSrc->ddckCKSrcBlt.dwColorSpaceLowValue ||
                           pixel > lpSrc->ddckCKSrcBlt.dwColorSpaceHighValue){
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

            case S3TC_ENCODE_RGB_FULL:
               k = 0;
               for(i = 0; i < 4; i++, p += lpSrc->lPitch - 4){
                  for(j = 0; j < 4; j++, p++){
                     if(j < cols && i < rows){
                        entry = &lpPal[*p];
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
            }
         }else{
            p = block;
            switch(rgb_mode){
            case S3TC_ENCODE_RGB_COLOR_KEY:
               k = 0;
               for(line = 0; line < 4; line++, p += lpSrc->lPitch - bpp * 4){
                  for(i = 0; i < 4; i++, p += bpp){
                     if(i < cols && line < rows){
                        if(((lpSrc->ddpfPixelFormat.dwRBitMask | lpSrc->ddpfPixelFormat.dwGBitMask | lpSrc->ddpfPixelFormat.dwBBitMask) &
                           *(unsigned long*)p) < lpSrc->ddckCKSrcBlt.dwColorSpaceLowValue ||
                           ((lpSrc->ddpfPixelFormat.dwRBitMask | lpSrc->ddpfPixelFormat.dwGBitMask | lpSrc->ddpfPixelFormat.dwBBitMask) &
                           *(unsigned long*)p) > lpSrc->ddckCKSrcBlt.dwColorSpaceHighValue){
                           pixel = (lpSrc->ddpfPixelFormat.dwRBitMask | lpSrc->ddpfPixelFormat.dwGBitMask | lpSrc->ddpfPixelFormat.dwBBitMask) &
                           *(unsigned long*)p;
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
               for(line = 0; line < 4; line++, p += lpSrc->lPitch - bpp * 4){
                  for(col = 0; col < 4; col++, p += bpp){
                     if(col < cols && line < rows){
                        pixel = *(unsigned long*)p;
                        if((lpSrc->ddpfPixelFormat.dwRGBAlphaBitMask & pixel) > threshold){
                           map[k++] = rgb.num_points;
                           point = rgb.points[rgb.num_points++];
                           for(c = 0; c < 3; c++)
                              point[c] = (double)((masks[c] & pixel) >> shift[c]) / (masks[c] >> shift[c]);
                           continue;
                        }
                        map[k++] = -1;
                     }else
                        map[k++] = -1;
                  }
               }
               break;

            case S3TC_ENCODE_RGB_FULL:
               k = 0;
               for(line = 0; line < 4; line++, p += lpSrc->lPitch - bpp * 4){
                  for(col = 0; col < 4; col++, p += bpp){
                     if(col < cols && line < rows){
                        value = *(unsigned long*)p;
                        map[k++] = rgb.num_points;
                        point = rgb.points[rgb.num_points++];
                        for(c = 0; c < 3; c++)
                           point[c] = (double)((masks[c] & value) >> shift[c]) / (masks[c] >> shift[c]);
                     }else
                        map[k++] = -1;
                  }
               }
               break;
            }
         }
                              //color block; 3 colors if some pixels are transparent
         rgb.num_colors = (rgb.num_points >= cols * rows) ? 4 : 3;
         if(!rgb.num_points){
            for(i = 0; i < 2; i++)
               rgb.ends[i][0] = rgb.ends[i][1] = rgb.ends[i][2] = 0;
         }else
            CodeRGBBlock(&rgb);
         for(i = 0; i < 2; i++)
            colors[i] = (unsigned short)((((rgb.ends[i][0] << 6) | rgb.ends[i][1]) << 5) | rgb.ends[i][2]);
         if(colors[0] == colors[1]){
            colors[1]++;
            for(k = 0; k < rgb.num_points; k++)
               rgb.indices[k] = 0;
            rgb.out_colors = 3;
         }
                              //the order of the colors selects the mode: colors[0] > colors[1] = 4 colors
         if((colors[1] < colors[0]) == (rgb.out_colors == 3)){
            color = colors[0];
            colors[0] = colors[1];
            colors[1] = color;
            swapped = 1;
         }else
            swapped = 0;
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

         if(lpS3TCProgressProc){
            progress += step;
            if(lpS3TCProgressProc(progress, lpArg1, lpArg2))
               return ERROR_ABORTED;
         }
      }
   }
   return 0;
}
