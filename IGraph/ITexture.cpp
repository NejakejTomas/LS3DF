#include "IGraph\ITexture.h"
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "s3tc\s3_intrf.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

                              //rw_data.dll (LS3D: _dtaOpen@8, _dtaRead@12, _dtaSeek@12, _dtaGetTime@12,
                              // _dtaOpenWrite@8, _dtaWrite@12, _dtaClose@4)
extern "C" int __stdcall dtaOpen(const char *name, int mode);
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
extern "C" int __stdcall dtaSeek(int handle, int pos, int mode);
extern "C" int __stdcall dtaGetTime(int handle, FILETIME *time, int mode);
extern "C" int __stdcall dtaOpenWrite(const char *name, int mode);
extern "C" int __stdcall dtaWrite(int handle, const void *buf, int size);
extern "C" int __stdcall dtaClose(int handle);

                              //versions of the cache files written by Create (after the magic "DXT" or "TEX")
static const unsigned short DXT_FILE_VERSION = 9;  //LS3DF 0x1009d8d0
static const unsigned short TEX_FILE_VERSION = 1;  //LS3DF 0x1009d8d2

                              //texture manager; names from LS3D publics
ITexture *m_RequestRingArray[256];  //LS3DF 0x101c5dc8
extern C_list<CREATED_TEXTURE> m_CreatedTextureList[];  //defined before ReleaseAllManagedTextures
                              //system memory copy of each size class (LS3DF 0x101c6208; not in LS3D, name is
                              // a guess)
CREATED_TEXTURE m_SysMemTexture[3];
extern C_list<MANAGED_TEXTURE*> m_ManagedTextureList;  //defined before ReleaseAllManagedTextures
                              //explicitly initialized: LS3DF has them after the other globals, in this order
int m_CurrentRingStart = 0;        //LS3DF 0x101c629c
int m_CurrentRingEnd = 0;          //LS3DF 0x101c62a0
int m_CurrentRingCnt = 0;          //LS3DF 0x101c62a4
int m_CurrentAllocatedVRAM[3] = {0, 0, 0};   //LS3DF 0x101c62a8, bytes in m_CreatedTextureList[i]

                              //drawn by Preload to get the texture into video memory
static TLVERTEX preload_vertex = { 0.0f, 0.0f, 0.0f, 1.0f, 0, 0, 0.0f, 0.0f };
                              //quads for Draw2D(int, int) and Draw2D(RECT, ...); x, y (and colors) set there
static TLVERTEX draw_verts[4] = {
   { 0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 0.0f, 0.0f },
   { 0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 1.0f, 0.0f },
   { 0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 0.0f, 1.0f },
   { 0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 1.0f, 1.0f },
};
static TLVERTEX draw_rect_verts[4] = {
   { 0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 0.0f, 0.0f },
   { 0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 1.0f, 0.0f },
   { 0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 0.0f, 1.0f },
   { 0.0f, 0.0f, 0.0f, 1.0f, 0xffffffff, 0, 1.0f, 1.0f },
};
                              //per size class: bytes to allocate, texture size
int m_MaxAllocatedVRAM[3] = { 0x100000, 0x100000, 0x100000 };  //LS3DF 0x100aae58
int m_TextureLevelSize[3] = { 256, 128, 64 };  //LS3DF 0x100aae64

//----------------------------

// LS3DF 0x10075c10
ITexture::ITexture(){
   uid = 0;
   init = false;
   d3d_texture = NULL;
   locked_surface = NULL;
   ref = 1;
   pixels = NULL;
   vram_size = 0;
   flags = 0;
   create_flags = 0;
   managed = NULL;
}

//----------------------------

// LS3DF 0x10075c50
ITexture::~ITexture(){
   Close();
}

//----------------------------

// LS3DF 0x10075cd0
int ITexture::Release(){
   if(--ref < 0){
      dbgPrintf("!! m_RefCount  ITexture this:0x%x", this);
      return 0;
   }
   if(!ref){
      delete this;
      return 0;
   }
   return ref;
}

//----------------------------

// LS3DF 0x10075d10
LS3D_RESULT ITexture::Duplicate(ITexture *src){
   D3DSURFACE_DESC desc;
   IDirect3DSurface8 *dst_surface, *src_surface;

   Close();
   if(src && src->init){
      flags = src->flags;
      create_flags = src->create_flags;
      file_name = src->file_name;
      title = src->title;
      alpha_file_name = src->alpha_file_name;
      alpha_title = src->alpha_title;
      size_x = src->size_x;
      size_y = src->size_y;
      color_key = src->color_key;
      if(src->pixels){
         pixels = new unsigned int[size_x * size_y];
         if(!pixels)
            return I3DERR_OUTOFMEM;
         memcpy(pixels, src->pixels, size_x * size_y * 4);
      }
      num_levels = src->num_levels;
      vram_size = src->vram_size;

      src->d3d_texture->GetLevelDesc(0, &desc);
      m_pD3DDevice8->CreateTexture(size_x, size_y, num_levels, 0, desc.Format, D3DPOOL_MANAGED, &d3d_texture);
      for(int i = num_levels; i--; ){
         src->d3d_texture->GetSurfaceLevel(i, &src_surface);
         d3d_texture->GetSurfaceLevel(i, &dst_surface);
         m_pD3DDevice8->CopyRects(src_surface, NULL, 0, dst_surface, NULL);
         src_surface->Release();
         dst_surface->Release();
      }
      m_UncachedTextureList.push_back(this);
      init = true;
      Preload();
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10075f30
LS3D_RESULT ITexture::Reload(){
   dbgPrintf("ITexture::Reload() - WAS NOT IMPLEMENTED !");
   return I3DERR_UNSUPPORTED;
}

//----------------------------
                              //'name' without the path; the end of 'name' if there is no '\' (as in LS3DF)
static inline const char *GetTitle(C_string &name){
   int len = name.Size();
   const char *cp = &name[0];
   const char *last_bslash = (const char*)-1;
   for(int i = len; i--; cp++){
      if(*cp == '\\')
         last_bslash = cp;
   }
   return (last_bslash + 1) ? last_bslash + 1 : cp;
}

//----------------------------

// LS3DF 0x10075f50
LS3D_RESULT ITexture::Create(const char *name, const char *alpha_name, unsigned int flags, unsigned short sx,
   unsigned short sy, unsigned short levels){
   unsigned char *image = NULL, *palette = NULL;
                              //bytes from the end of a row back to the start of the row above it
   unsigned int line_step = 0;
   unsigned char *alpha_image = NULL, *alpha_palette = NULL;
   unsigned int alpha_line_step = 0;
   FILETIME alpha_time;
   alpha_time.dwHighDateTime = 0;
   alpha_time.dwLowDateTime = 0;
                              //8-bit alpha made from the alpha image
   unsigned char *alpha = NULL;
   unsigned char bpp = 0;
   BITMAPINFOHEADER bmi, alpha_bmi;
   FILETIME time;

   Close();
   this->flags = flags;
   create_flags = flags;
                              //loaded later by the texture manager
   if(flags&TEXTF_MANAGED){
      file_name = name;
      title = GetTitle(file_name);
      if(AddTextureToTextureManager(this, name, this->flags)){
         init = true;
         m_CachedTextureList.push_back(this);
         return I3D_OK;
      }
      return I3DERR_GENERIC;
   }

                              //the size is rounded up to a power of two (at least 4 with DXT hardware), after
                              // scaling it down to the hardware's maximum
   if(flags&ITC_MEM_IMAGE){
      this->flags = flags | ITC_NOT_SHARED;
      if(!name)
         return I3DERR_INVALIDPARAMS;
      const BITMAPINFOHEADER *mem_bmi = (const BITMAPINFOHEADER*)name;
      if(sx > 0)
         size_x = sx;
      else
         size_x = (unsigned short)mem_bmi->biWidth;
      if(sy > 0)
         size_y = sy;
      else
         size_y = (unsigned short)mem_bmi->biHeight;
      unsigned short width = size_x, height = size_y;
      if(this->flags&ITC_HALF_SIZE){
         width >>= 1;
         height >>= 1;
      }
      float scale_x = 1.0f;
      if(width > m_MaxTextureWidth)
         scale_x = (float)m_MaxTextureWidth / width;
      float scale_y = 1.0f;
      if(height > m_MaxTextureHeight)
         scale_y = (float)m_MaxTextureHeight / height;
      double scale = scale_x < scale_y ? scale_x : scale_y;
      width = (unsigned short)(width * scale);
      height = (unsigned short)(height * scale);
      unsigned short pow2_x;
      if(m_HardwareCaps&HWCAPS_DXT_TEXTURES)
         pow2_x = 4;
      else
         pow2_x = 1;
      unsigned short pow2_y;
      if(m_HardwareCaps&HWCAPS_DXT_TEXTURES)
         pow2_y = 4;
      else
         pow2_y = 1;
      while(width > pow2_x)
         pow2_x <<= 1;
      while(height > pow2_y)
         pow2_y <<= 1;
      size_x = pow2_x;
      size_y = pow2_y;
      if(!LoadImage(name, 0, 0, this->flags, (void**)&image, (void**)&palette, &bmi, true, NULL, -1))
         return I3DERR_FILECORRUPTED;
      line_step = (bmi.biBitCount / 8) * bmi.biWidth + bmi.biXPelsPerMeter;
   }else
   if(name){
      this->flags = flags & ~ITC_EMPTY;
      file_name = name;
      int file_handle = -1;
      LS3D_RESULT ir = pGlobalIGraph->GetImageInfo(name, size_x, size_y, bpp, 0, &file_handle);
      if(I3D_FAIL(ir))
         return ir;
      title = GetTitle(file_name);
      if(this->flags&ITC_IMAGE_ALPHA){
         if(bpp == 8 || bpp == 24)
            this->flags &= ~ITC_IMAGE_ALPHA;
         if(bpp == 16)
            this->flags |= ITC_COLORKEY;
      }
      if(sx > 0)
         size_x = sx;
      if(sy > 0)
         size_y = sy;
      if(!(this->flags&ITC_KEEP_SIZE)){
         unsigned short width = size_x, height = size_y;
         if(this->flags&ITC_HALF_SIZE){
            width >>= 1;
            height >>= 1;
         }
         float scale_x = 1.0f;
         if(width > m_MaxTextureWidth)
            scale_x = (float)m_MaxTextureWidth / width;
         float scale_y = 1.0f;
         if(height > m_MaxTextureHeight)
            scale_y = (float)m_MaxTextureHeight / height;
         float scale = scale_x < scale_y ? scale_x : scale_y;
         width = (unsigned short)(width * scale);
         height = (unsigned short)(height * scale);
         unsigned short pow2_x;
         if(m_HardwareCaps&HWCAPS_DXT_TEXTURES)
            pow2_x = 4;
         else
            pow2_x = 1;
         unsigned short pow2_y;
         if(m_HardwareCaps&HWCAPS_DXT_TEXTURES)
            pow2_y = 4;
         else
            pow2_y = 1;
         while(width > pow2_x)
            pow2_x <<= 1;
         while(height > pow2_y)
            pow2_y <<= 1;
         size_x = pow2_x;
         size_y = pow2_y;
      }
      if(!LoadImage(name, 0, 0, this->flags, (void**)&image, (void**)&palette, &bmi, false, &time,
         file_handle))
         return I3DERR_FILECORRUPTED;
      line_step = (bmi.biBitCount / 8) * bmi.biWidth + bmi.biXPelsPerMeter;
   }else{
      if(!(flags&ITC_EMPTY)){
         dbgPrintf("ITexture::Create() - Warning! Neither Texture nor Alpha was specified, "
            "but ITC_EMPTY wasn't used!");
         this->flags |= ITC_EMPTY;
      }
      unsigned short scaled_x = sx, scaled_y = sy;
      size_x = scaled_x;
      size_y = scaled_y;
      if(this->flags&ITC_HALF_SIZE){
         scaled_x >>= 1;
         scaled_y >>= 1;
      }
      if(!(this->flags&ITC_KEEP_SIZE)){
         float scale_x = 1.0f;
         if(scaled_x > m_MaxTextureWidth)
            scale_x = (float)m_MaxTextureWidth / scaled_x;
         float scale_y = 1.0f;
         if(scaled_y > m_MaxTextureHeight)
            scale_y = (float)m_MaxTextureHeight / scaled_y;
         float scale = scale_x < scale_y ? scale_x : scale_y;
         scaled_x = (unsigned short)(scaled_x * scale);
         scaled_y = (unsigned short)(scaled_y * scale);
         unsigned short pow2_x;
         if(m_HardwareCaps&HWCAPS_DXT_TEXTURES)
            pow2_x = 4;
         else
            pow2_x = 1;
         unsigned short pow2_y;
         if(m_HardwareCaps&HWCAPS_DXT_TEXTURES)
            pow2_y = 4;
         else
            pow2_y = 1;
         while(scaled_x > pow2_x)
            pow2_x <<= 1;
         while(scaled_y > pow2_y)
            pow2_y <<= 1;
         size_x = pow2_x;
         size_y = pow2_y;
      }
   }

   if(alpha_name && *alpha_name && !(this->flags&ITC_USE_ALPHA)){
      dbgPrintf("ITexture::Create() - Warning! AlphaName was specified, but ITC_USE_ALPHA wasn't! (%s, %s)",
         name, alpha_name);
      this->flags |= ITC_USE_ALPHA;
   }
   if(this->flags&ITC_USE_ALPHA){
      if(alpha_name){
         alpha_file_name = alpha_name;
         if(!LoadImage(alpha_name, bmi.biWidth, bmi.biHeight, this->flags, (void**)&alpha_image,
            (void**)&alpha_palette, &alpha_bmi, false, &alpha_time, -1)){
            delete palette;
            delete image;
            return I3DERR_NOFILE1;
         }
         alpha_title = GetTitle(alpha_file_name);
         alpha = new unsigned char[alpha_bmi.biXPelsPerMeter * alpha_bmi.biHeight];
         if(!alpha){
            delete image;
            delete alpha_image;
            delete palette;
            delete alpha_palette;
            return I3DERR_OUTOFMEM;
         }
                              //gray = (77 * R + 154 * G + 25 * B) / 256
         switch(alpha_bmi.biBitCount / 8){
         case 1:
            {
               const unsigned char *src = alpha_image;
               unsigned char *dst = alpha;
               for(int y = alpha_bmi.biHeight - 1; y >= 0; y--){
                  for(int x = 0; x < alpha_bmi.biWidth; x++){
                     const unsigned char *rgb = alpha_palette + *src * 4;
                     *dst++ = ((rgb[2] + rgb[1] * 2) * 77 + rgb[0] * 25) >> 8;
                     src++;
                  }
               }
            }
            break;
         case 3:
            {
               const unsigned char *src = alpha_image;
               unsigned char *dst = alpha;
               for(int y = alpha_bmi.biHeight - 1; y >= 0; y--){
                  for(int x = 0; x < alpha_bmi.biWidth; x++){
                     *dst++ = ((src[2] + src[1] * 2) * 77 + src[0] * 25) >> 8;
                     src += 3;
                  }
               }
            }
            break;
         default:
                              //prints the main image's format
            dbgPrintf("IImage::Create() - Unsuppoted ALPHA source file %i bit [ %i(%i), %i ] format. "
               "Only 8,24 bit are supported ! : %s",
               bmi.biBitCount, bmi.biWidth, bmi.biBitCount * bmi.biWidth / 8, bmi.biHeight, alpha_name);
            delete image;
            delete alpha_image;
            delete palette;
            delete alpha_palette;
            return I3DERR_BADTEXTUREFORMAT;
         }
         alpha_bmi.biXPelsPerMeter = alpha_bmi.biWidth;
         alpha_bmi.biBitCount = 8;
         alpha_line_step = alpha_bmi.biWidth + alpha_bmi.biXPelsPerMeter;
         delete alpha_image;
         alpha_image = NULL;
         delete alpha_palette;
         alpha_palette = NULL;
      }else
      if(!(this->flags&ITC_EMPTY)){
         this->flags &= ~ITC_USE_ALPHA;
         dbgPrintf("ITexture::Create() - Warning! ITC_USE_ALPHA specified, but ( AlphaName == NULL ) !!  %s",
            name);
      }
   }

                              //texture format; DXT textures are made in 'compress_format' first, then
                              // compressed
   D3DFORMAT format;
   D3DFORMAT compress_format = D3DFMT_UNKNOWN;
   unsigned short compress_type = 0;   //CT_FORMAT_..., 0 = not compressed
   if((this->flags&ITC_TRUECOLOR) && m_TrueColorTexturePixelFormat)
      format = m_TrueColorTexturePixelFormat;
   else{
      this->flags &= ~ITC_TRUECOLOR;
      if((this->flags&(ITC_IMAGE_ALPHA|ITC_USE_ALPHA)) && !(this->flags&ITC_COLORKEY)){
                              //the reference is not in the original (unknown form; it gives LS3DF's reload order
                              // after the mipmap x loop)
         const unsigned int &flags_ref = this->flags;
         if((flags_ref&ITC_DXT) && m_DXTAlphaTexturePixelFormat){
            format = m_DXTAlphaTexturePixelFormat;
            compress_type = CT_FORMAT_A4R4G4B4;
            compress_format = m_AlphaTexturePixelFormat;
         }else
            format = m_AlphaTexturePixelFormat;
      }else
      if(this->flags&ITC_COLORKEY){
                              //mipmaps: full alpha (1-bit alpha doesn't average)
         if(!(this->flags&ITC_MIPMAP)){
            if((this->flags&ITC_DXT) && m_DXTTexturePixelFormat){
               format = m_DXTTexturePixelFormat;
               compress_type = CT_FORMAT_A1R5G5B5;
               compress_format = m_Alpha1TexturePixelFormat;
            }else
               format = m_Alpha1TexturePixelFormat;
         }else{
            if((this->flags&ITC_DXT) && m_DXTAlphaTexturePixelFormat){
               format = m_DXTAlphaTexturePixelFormat;
               compress_type = CT_FORMAT_A4R4G4B4;
               compress_format = m_AlphaTexturePixelFormat;
            }else
               format = m_AlphaTexturePixelFormat;
         }
      }else{
         if((this->flags&ITC_DXT) && m_DXTTexturePixelFormat){
            format = m_DXTTexturePixelFormat;
            compress_type = CT_FORMAT_A1R5G5B5_OPAQUE;
            compress_format = m_Alpha1TexturePixelFormat;
         }else
            format = m_TexturePixelFormat;
      }
   }
   this->format = format;
   if(!(this->flags&ITC_MIPMAP))
      levels = 1;
                              //bug of the original: the result is not checked (LS3D checks it)
   m_pD3DDevice8->CreateTexture(size_x, size_y, levels, 0, format, D3DPOOL_MANAGED, &d3d_texture);
   num_levels = (unsigned short)d3d_texture->GetLevelCount();

                              //try the cache file of the converted texture
   if(!(this->flags&(ITC_MEM_IMAGE|ITC_KEEP_PIXELS|ITC_EMPTY))){
      bool loaded = false;
      if(compress_type == CT_FORMAT_A1R5G5B5_OPAQUE)
         loaded = m_TryPresavedDXT(name, NULL, CT_FORMAT_A1R5G5B5_OPAQUE, &time, NULL);
      else
      if(compress_type > CT_FORMAT_A1R5G5B5_OPAQUE)
         loaded = m_TryPresavedDXT(name, alpha_title, compress_type, &time, &alpha_time);
      else
      if(this->format == D3DFMT_R5G6B5 || this->format == D3DFMT_X1R5G5B5 || this->format == D3DFMT_A1R5G5B5)
         loaded = m_TryPresaved_555_565(name, &time);
      if(loaded){
         init = true;
         if(!(this->flags&ITC_NOT_SHARED))
            m_CachedTextureList.push_back(this);
         else
            m_UncachedTextureList.push_back(this);
         delete image;
         delete palette;
         Preload();
         return I3D_OK;
      }
   }

                              //convert the image to ARGB in 'pixels' (rows top-down; the image's rows are
                              // bottom-up)
   if(!(this->flags&ITC_EMPTY)){
      pixels = new unsigned int[bmi.biHeight * bmi.biWidth];
      if(!pixels){
         delete image;
         delete palette;
         return I3DERR_OUTOFMEM;
      }
      color_key = 0;
      switch(bmi.biBitCount){
      case 8:
         {
                              //color key = palette entry 0 (B, G, R) in 'format'
            switch(format){
            case D3DFMT_R5G6B5:
               color_key = ((palette[2] >> 3) << 11) | ((palette[1] >> 2) << 5) | (palette[0] >> 3);
               break;
            case D3DFMT_A8R8G8B8: color_key = (palette[2] << 16) | (palette[1] << 8) | palette[0]; break;
            case D3DFMT_A4R4G4B4:
               color_key = ((palette[2] >> 4) << 8) | ((palette[1] >> 4) << 4) | (palette[0] >> 4);
               break;
            case D3DFMT_DXT3:
               color_key = ((palette[2] >> 4) << 8) | ((palette[1] >> 4) << 4) | (palette[0] >> 4);
               break;
            case D3DFMT_X1R5G5B5:
            case D3DFMT_A1R5G5B5:
            case D3DFMT_DXT1:
               color_key = ((palette[2] >> 3) << 10) | ((palette[1] >> 3) << 5) | (palette[0] >> 3);
               break;
            }
            const unsigned char *alpha_src = NULL;
            if(alpha)
               alpha_src = alpha + (alpha_bmi.biHeight - 1) * alpha_bmi.biWidth;
            const unsigned char *src = image + (bmi.biHeight - 1) * bmi.biXPelsPerMeter;
            unsigned char *dst = (unsigned char*)pixels;
                              //not set for other formats (LS3DF compares with the last value)
            unsigned int color;
            for(int y = bmi.biHeight - 1; y >= 0; y--){
               for(int x = 0; x < bmi.biWidth; x++){
                  unsigned char index = *src;
                  if(alpha_src)
                     *dst = *alpha_src++;
                  else
                  if(this->flags&ITC_COLORKEY){
                     switch(format){
                     case D3DFMT_R5G6B5:
                        color = ((palette[index * 4 + 2] >> 3) << 11) | ((palette[index * 4 + 1] >> 2) << 5) |
                           (palette[index * 4] >> 3);
                        break;
                     case D3DFMT_A8R8G8B8:
                        color = (palette[index * 4 + 2] << 16) | (palette[index * 4 + 1] << 8) | palette[index * 4];
                        break;
                     case D3DFMT_A4R4G4B4:
                        color = ((palette[index * 4 + 2] >> 4) << 8) | ((palette[index * 4 + 1] >> 4) << 4) |
                           (palette[index * 4] >> 4);
                        break;
                     case D3DFMT_DXT3:
                        color = ((palette[index * 4 + 2] >> 4) << 8) | ((palette[index * 4 + 1] >> 4) << 4) |
                           (palette[index * 4] >> 4);
                        break;
                     case D3DFMT_X1R5G5B5:
                     case D3DFMT_A1R5G5B5:
                     case D3DFMT_DXT1:
                        color = ((palette[index * 4 + 2] >> 3) << 10) | ((palette[index * 4 + 1] >> 3) << 5) |
                           (palette[index * 4] >> 3);
                        break;
                     }
                     *dst = (color == color_key) ? 0 : 0xff;
                  }else
                     *dst = 0xff;
                  dst++;
                  *dst++ = palette[index * 4 + 2];
                  *dst++ = palette[index * 4 + 1];
                  *dst++ = palette[index * 4];
                  src++;
               }
               src -= line_step;
               alpha_src -= alpha_line_step;
            }
         }
         break;
      case 16:
         {
            unsigned char *dst = (unsigned char*)pixels;
            const unsigned char *alpha_src = NULL;
            if(alpha)
               alpha_src = alpha + (alpha_bmi.biHeight - 1) * alpha_bmi.biXPelsPerMeter;
            const unsigned short *src =
               (const unsigned short*)(image + (bmi.biHeight - 1) * bmi.biXPelsPerMeter);
                              //in pixels
            line_step >>= 1;
            for(int y = bmi.biHeight - 1; y >= 0; y--){
               for(int x = 0; x < bmi.biWidth; x++){
                  unsigned char r = (*src >> 7) & 0xf8, g = (*src >> 2) & 0xf8, b = *src << 3;
                  if(this->flags&ITC_IMAGE_ALPHA)
                     *dst = (*src & 0x8000) ? 0xff : 0;
                  else
                  if(alpha_src)
                     *dst = *alpha_src++;
                  else
                  if((this->flags&ITC_COLORKEY) && *src == color_key)
                     *dst = 0;
                  else
                     *dst = 0xff;
                  *++dst = r;
                  *++dst = g;
                  *++dst = b;
                  dst++;
                  src++;
               }
               src -= line_step;
               alpha_src -= alpha_line_step;
            }
         }
         break;
      case 24:
         {
            unsigned char *dst = (unsigned char*)pixels;
            const unsigned char *alpha_src = NULL;
            if(alpha)
               alpha_src = alpha + (alpha_bmi.biHeight - 1) * alpha_bmi.biXPelsPerMeter;
            const unsigned char *src = image + (bmi.biHeight - 1) * bmi.biXPelsPerMeter;
            for(int y = bmi.biHeight - 1; y >= 0; y--){
               for(int x = 0; x < bmi.biWidth; x++){
                  unsigned char r = src[2], g = src[1], b = src[0];
                  if(alpha_src)
                     *dst = *alpha_src++;
                  else
                              //only blue is compared with the color key (as in LS3DF)
                  if((this->flags&ITC_COLORKEY) && b == color_key)
                     *dst = 0;
                  else
                     *dst = 0xff;
                  *++dst = r;
                  *++dst = g;
                  *++dst = b;
                  dst++;
                  src += 3;
               }
               src -= line_step;
               alpha_src -= alpha_line_step;
            }
         }
         break;
      case 32:
         {
            unsigned char *dst = (unsigned char*)pixels;
            const unsigned char *alpha_src = NULL;
            if(alpha)
               alpha_src = alpha + (alpha_bmi.biHeight - 1) * alpha_bmi.biXPelsPerMeter;
            const unsigned char *src = image + (bmi.biHeight - 1) * bmi.biXPelsPerMeter;
            for(int y = bmi.biHeight - 1; y >= 0; y--){
               for(int x = 0; x < bmi.biWidth; x++){
                  unsigned char r = src[2], b = src[0], g = src[1];
                  if(this->flags&ITC_IMAGE_ALPHA)
                     *dst = src[3];
                  else
                  if(alpha_src)
                     *dst = *alpha_src++;
                  else
                  if((this->flags&ITC_COLORKEY) && b == color_key)
                     *dst = 0;
                  else
                     *dst = 0xff;
                  *++dst = r;
                  *++dst = g;
                  *++dst = b;
                  dst++;
                  src += 4;
               }
               src -= line_step;
               alpha_src -= alpha_line_step;
            }
         }
         break;
      default:
         dbgPrintf("IImage::Create() - Unsuppoted source file %i bit [ %i(%i), %i ] format. "
            "Only 8,16,24,32 bit are supported ! : %s",
            bmi.biBitCount, bmi.biWidth, bmi.biBitCount * bmi.biWidth / 8, bmi.biHeight, name);
         delete image;
         delete palette;
         delete alpha;
         return I3DERR_BADTEXTUREFORMAT;
      }
      delete image;
      delete palette;
      delete alpha;
   }
   if(!(this->flags&ITC_EMPTY) && (size_x != bmi.biWidth || size_y != bmi.biHeight)){
      unsigned char *resized = NULL;
      pGlobalIGraph->ResizeImage(bmi.biWidth, bmi.biHeight, bmi.biWidth * 4, (unsigned char*)pixels, size_x,
         size_y, size_x * 4, &resized, 4, 1);
      delete pixels;
      pixels = (unsigned int*)resized;
   }

   if(!(this->flags&ITC_MEM_IMAGE) && compress_type >= 1 &&
      m_TryPresavedDXT(name, alpha_title, compress_type, &time, &alpha_time)){
      init = true;
      if(!(this->flags&ITC_NOT_SHARED))
         m_CachedTextureList.push_back(this);
      else
         m_UncachedTextureList.push_back(this);
      Preload();
      return I3D_OK;
   }

                              //fill the levels; a level is made from the one before it in 'mip_src' (each pixel
                              // of the smaller level from 2x2 pixels, weights 3/8 3/8 1/8 1/8)
   unsigned int level_sy = size_y, level_sx = size_x;
   unsigned int pitch = size_x * 4;
   unsigned char *mip_src = NULL, *mip_dst = NULL;
   if(!(this->flags&ITC_EMPTY) && num_levels > 1){
      mip_src = new unsigned char[level_sx * level_sy * 4];
      if(!mip_src)
         return I3DERR_GENERIC;
      memcpy(mip_src, pixels, size_x * size_y * 4);
      mip_dst = new unsigned char[size_x * size_y * 2];
      if(!mip_dst){
         delete mip_src;
         return I3DERR_OUTOFMEM;
      }
   }
                              //texture in the uncompressed format, for CompressTexture
   IDirect3DTexture8 *src_texture = NULL;
   if(!(this->flags&ITC_EMPTY) && compress_format != D3DFMT_UNKNOWN){
      if(FAILED(m_pD3DDevice8->CreateTexture(size_x, size_y, levels, 0, compress_format,
         D3DPOOL_MANAGED, &src_texture))){
         delete mip_src;
         delete mip_dst;
         return I3DERR_GENERIC;
      }
   }
   for(int level = 0; level < num_levels; level++){
      IDirect3DSurface8 *surface;
      if(FAILED(d3d_texture->GetSurfaceLevel(level, &surface))){
         if(src_texture)
            src_texture->Release();
         delete mip_src;
         delete mip_dst;
         return I3DERR_GENERIC;
      }
      D3DSURFACE_DESC desc;
      if(FAILED(surface->GetDesc(&desc))){
         surface->Release();
         if(src_texture)
            src_texture->Release();
         delete mip_src;
         delete mip_dst;
         return I3DERR_GENERIC;
      }
      vram_size += desc.Size;
      if(!(this->flags&ITC_EMPTY)){
         bool ok;
         if(!level){
            if(src_texture){
               IDirect3DSurface8 *src_surface;
               if(FAILED(src_texture->GetSurfaceLevel(0, &src_surface))){
                  surface->Release();
                  src_texture->Release();
                  delete mip_src;
                  delete mip_dst;
                  return I3DERR_GENERIC;
               }
               ok = m_Convert((unsigned char*)pixels, src_surface, size_x, size_y, 0);
               CompressTexture(file_name, compress_type, src_surface, surface);
               src_surface->Release();
            }else
               ok = m_Convert((unsigned char*)pixels, surface, size_x, size_y, compress_type);
         }else{
                              //the next level's row length
            unsigned int dst_pitch = pitch / 2;
            for(int y = 0, dy = 0; y < (int)level_sy - 1; dy++, y += 2){
               for(int x = 0, dx = 0; x < (int)level_sx - 1; dx++, x += 2){
                              //one index for the 2x2 pixels (top left, bottom left, top right, bottom right)
                              // and the destination pixel (as in LS3DF)
                  int i = y * pitch + x * 4;
                  unsigned short b0 = mip_src[i + 0], g0 = mip_src[i + 1], r0 = mip_src[i + 2], a0 = mip_src[i + 3];
                  i = (y + 1) * pitch + x * 4;
                  unsigned short b2 = mip_src[i + 0], g2 = mip_src[i + 1], r2 = mip_src[i + 2], a2 = mip_src[i + 3];
                  i = y * pitch + (x + 1) * 4;
                  unsigned short b1 = mip_src[i + 0], g1 = mip_src[i + 1], r1 = mip_src[i + 2], a1 = mip_src[i + 3];
                  i = (y + 1) * pitch + (x + 1) * 4;
                  unsigned short b3 = mip_src[i + 0], g3 = mip_src[i + 1], r3 = mip_src[i + 2], a3 = mip_src[i + 3];
                  i = dy * dst_pitch + dx * 4;
                  mip_dst[i + 0] = ((b1 * 3) >> 3) + ((b2 * 3) >> 3) + (b3 >> 3) + (b0 >> 3);
                  mip_dst[i + 1] = ((g1 * 3) >> 3) + ((g2 * 3) >> 3) + (g3 >> 3) + (g0 >> 3);
                  mip_dst[i + 2] = ((r1 * 3) >> 3) + ((r2 * 3) >> 3) + (r3 >> 3) + (r0 >> 3);
                  mip_dst[i + 3] = ((a1 * 3) >> 3) + ((a2 * 3) >> 3) + (a3 >> 3) + (a0 >> 3);
               }
            }
            level_sx >>= 1;
            level_sy >>= 1;
            if(!level_sx)
               level_sx = 1;
            if(!level_sy)
               level_sy = 1;
            pitch /= 2;
            if(src_texture){
               IDirect3DSurface8 *src_surface;
               if(FAILED(src_texture->GetSurfaceLevel(level, &src_surface))){
                  surface->Release();
                  src_texture->Release();
                  delete mip_src;
                  delete mip_dst;
                  return I3DERR_GENERIC;
               }
               ok = m_Convert(mip_dst, src_surface, level_sx, level_sy, 0);
               CompressTexture(file_name, compress_type, src_surface, surface);
               src_surface->Release();
            }else
               ok = m_Convert(mip_dst, surface, level_sx, level_sy, compress_type);
            unsigned char *swap = mip_dst;
            mip_dst = mip_src;
            mip_src = swap;
         }
                              //bug of the original: 'surface' is not released
         if(!ok){
            if(src_texture)
               src_texture->Release();
            delete mip_src;
            delete mip_dst;
            return I3DERR_GENERIC;
         }
      }
      surface->Release();
   }

   if(this->flags&ITC_EMPTY){
      if(this->flags&ITC_FILL)
         Fill(NULL, 0, 0);
      m_UncachedTextureList.push_back(this);
      init = true;
      return I3D_OK;
   }
   if(!(this->flags&ITC_KEEP_PIXELS)){
      delete pixels;
      pixels = NULL;
   }
   if(src_texture)
      src_texture->Release();
   delete mip_src;
   delete mip_dst;
   if(!(this->flags&ITC_NOT_SHARED))
      m_CachedTextureList.push_back(this);
   else
      m_UncachedTextureList.push_back(this);
   init = true;
   Preload();

                              //write the cache files read by m_TryPresavedDXT and m_TryPresaved_555_565: name
                              // without the extension (DXT3: + "_" + alpha name without the extension),
                              // "_<levels>", "L" with ITC_HALF_SIZE, ".DX<compress_type>" or ".565"/".555"
   if(!(this->flags&ITC_MEM_IMAGE) && compress_type > 0){
      char cache_name[256];
      memset(cache_name, 0, sizeof(cache_name) - 1);
      int len = strlen(name) - 4;
      strncpy(cache_name, name, len);
      if(alpha_title && compress_type == CT_FORMAT_A4R4G4B4){
         strcat(cache_name, "_");
         int alpha_len = strlen(alpha_title) - 4;
         len += alpha_len + 1;
         strncat(cache_name, alpha_title, alpha_len);
      }
      char num[16];
      itoa(num_levels, num, 10);
      cache_name[len] = '_';
      strcat(cache_name, num);
      if(this->flags&ITC_HALF_SIZE)
         strcat(cache_name, "L");
      strcat(cache_name, ".");
      len = strlen(cache_name);
      cache_name[len] = 'D';
      cache_name[len + 1] = 'X';
      cache_name[len + 2] = '0' + compress_type;
      cache_name[len + 3] = 0;
      int h = dtaOpenWrite(cache_name, 0x10000);
      if(h == -1){
         dbgPrintf("ITexture::Create() - Can't create %s !!!", cache_name);
         return I3D_OK;
      }
      dtaWrite(h, "DXT\0", 4);
      dtaWrite(h, &DXT_FILE_VERSION, 2);
      unsigned int size[2] = { size_x, size_y };
      dtaWrite(h, size, 8);
      dtaWrite(h, &time, 8);
      if(format == D3DFMT_DXT3)
         dtaWrite(h, &alpha_time, 8);
      for(int i = 0; i < num_levels; i++){
         IDirect3DSurface8 *surface;
         D3DSURFACE_DESC desc;
         D3DLOCKED_RECT lr;
                              //bug of the original: 'surface' is not released when GetDesc or LockRect fails
         if(FAILED(d3d_texture->GetSurfaceLevel(i, &surface))){
            dtaClose(h);
            dbgPrintf("ITexture::Create() - Can't create %s !!!", cache_name);
            return I3D_OK;
         }
         if(FAILED(surface->GetDesc(&desc))){
            dtaClose(h);
            dbgPrintf("ITexture::Create() - Can't create %s !!!", cache_name);
            return I3D_OK;
         }
         if(FAILED(surface->LockRect(&lr, NULL, 0))){
            dtaClose(h);
            dbgPrintf("ITexture::Create() - Can't create %s !!!", cache_name);
            return I3D_OK;
         }
         dtaWrite(h, lr.pBits, desc.Size);
         surface->UnlockRect();
         surface->Release();
      }
      dtaClose(h);
   }
   if(!(this->flags&ITC_MEM_IMAGE) &&
      (this->format == D3DFMT_R5G6B5 || this->format == D3DFMT_X1R5G5B5 || this->format == D3DFMT_A1R5G5B5)){
      char cache_name[256];
      memset(cache_name, 0, sizeof(cache_name) - 1);
      int len = strlen(name) - 4;
      strncpy(cache_name, name, len);
      char num[16];
      itoa(num_levels, num, 10);
      cache_name[len] = '_';
      strcat(cache_name, num);
      if(this->flags&ITC_HALF_SIZE)
         strcat(cache_name, "L");
      strcat(cache_name, ".");
      len = strlen(cache_name);
      cache_name[len] = '5';
      if(this->format == D3DFMT_R5G6B5)
         cache_name[len + 1] = '6';
      else
         cache_name[len + 1] = '5';
      cache_name[len + 2] = '5';
      cache_name[len + 3] = 0;
      int h = dtaOpenWrite(cache_name, 0x10000);
      if(h == -1){
         dbgPrintf("ITexture::Create() - Can't create %s !!!", cache_name);
         return I3D_OK;
      }
      dtaWrite(h, "TEX\0", 4);
      dtaWrite(h, &TEX_FILE_VERSION, 2);
      unsigned int size[2] = { size_x, size_y };
      dtaWrite(h, size, 8);
      dtaWrite(h, &time, 8);
      for(int i = 0; i < num_levels; i++){
         IDirect3DSurface8 *surface;
         D3DSURFACE_DESC desc;
         D3DLOCKED_RECT lr;
                              //bug of the original: 'surface' is not released when GetDesc or LockRect fails
         if(FAILED(d3d_texture->GetSurfaceLevel(i, &surface))){
            dtaClose(h);
            dbgPrintf("ITexture::Create() - Can't create %s !!!", cache_name);
            return I3D_OK;
         }
         if(FAILED(surface->GetDesc(&desc))){
            dtaClose(h);
            dbgPrintf("ITexture::Create() - Can't create %s !!!", cache_name);
            return I3D_OK;
         }
         if(FAILED(surface->LockRect(&lr, NULL, 0))){
            dtaClose(h);
            dbgPrintf("ITexture::Create() - Can't create %s !!!", cache_name);
            return I3D_OK;
         }
         dtaWrite(h, lr.pBits, desc.Size);
         surface->UnlockRect();
         surface->Release();
      }
      dtaClose(h);
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10078190
bool ITexture::m_TryPresavedDXT(const char *name, const char *alpha_name, int format, FILETIME *time,
   FILETIME *alpha_time){

                              //cache file name, made as in Create
   char cache_name[256];
   memset(cache_name, 0, sizeof(cache_name) - 1);
   int len = strlen(name) - 4;
   strncpy(cache_name, name, len);
   if(alpha_name && format == CT_FORMAT_A4R4G4B4){
      strcat(cache_name, "_");
      int alpha_len = strlen(alpha_name) - 4;
      len += alpha_len + 1;
      strncat(cache_name, alpha_name, alpha_len);
   }
   char num[20];
   itoa(num_levels, num, 10);
   cache_name[len] = '_';
   strcat(cache_name, num);
   if(flags&ITC_HALF_SIZE)
      strcat(cache_name, "L");
   strcat(cache_name, ".");
   len = strlen(cache_name);
   cache_name[len] = 'D';
   cache_name[len + 1] = 'X';
   cache_name[len + 2] = '0' + format;
   cache_name[len + 3] = 0;

   int h = dtaOpen(cache_name, 0);
   if(h == -1)
      return false;
   char magic[5];
   magic[4] = 0;
   dtaRead(h, magic, 4);
   if(magic[0] != 'D' || magic[1] != 'X' || magic[2] != 'T'){
      dtaClose(h);
      return false;
   }
   unsigned short version = 0xffff;
   dtaRead(h, &version, 2);
   if(version != DXT_FILE_VERSION){
      dtaClose(h);
      return false;
   }
   unsigned int size[2] = { 0, 0 };
   dtaRead(h, size, 8);
   if(size[0] != size_x || size[1] != size_y){
      dtaClose(h);
      return false;
   }
                              //the file times are read, but not compared with 'time' and 'alpha_time'
   FILETIME file_time;
   dtaRead(h, &file_time, 8);
   if(format == CT_FORMAT_A4R4G4B4){
      FILETIME file_alpha_time;
      dtaRead(h, &file_alpha_time, 8);
   }
   vram_size = 0;
   for(int i = 0; i < num_levels; i++){
      IDirect3DSurface8 *surface;
      D3DSURFACE_DESC desc;
      D3DLOCKED_RECT lr;
      d3d_texture->GetSurfaceLevel(i, &surface);
      surface->GetDesc(&desc);
      vram_size += desc.Size;
      surface->LockRect(&lr, NULL, 0);
      dtaRead(h, lr.pBits, desc.Size);
      surface->UnlockRect();
      surface->Release();
   }
   dtaClose(h);
   return true;
}

//----------------------------

// LS3DF 0x10078430
bool ITexture::m_TryPresaved_555_565(const char *name, FILETIME *time){

                              //cache file name, made as in Create
   char cache_name[256];
   memset(cache_name, 0, sizeof(cache_name) - 1);
   int len = strlen(name) - 4;
   strncpy(cache_name, name, len);
   char num[20];
   itoa(num_levels, num, 10);
   cache_name[len] = '_';
   strcat(cache_name, num);
   if(flags&ITC_HALF_SIZE)
      strcat(cache_name, "L");
   strcat(cache_name, ".");
   len = strlen(cache_name);
   cache_name[len] = '5';
   if(format == D3DFMT_R5G6B5)
      cache_name[len + 1] = '6';
   else
      cache_name[len + 1] = '5';
   cache_name[len + 2] = '5';
   cache_name[len + 3] = 0;

   int h = dtaOpen(cache_name, 0);
   if(h == -1)
      return false;
   char magic[5];
   magic[4] = 0;
   dtaRead(h, magic, 4);
   if(magic[0] != 'T' || magic[1] != 'E' || magic[2] != 'X'){
      dtaClose(h);
      return false;
   }
   unsigned short version = 0xffff;
   dtaRead(h, &version, 2);
   if(version != TEX_FILE_VERSION){
      dtaClose(h);
      return false;
   }
   unsigned int size[2] = { 0, 0 };
   dtaRead(h, size, 8);
   if(size[0] != size_x || size[1] != size_y){
      dtaClose(h);
      return false;
   }
                              //the file time is read, but not compared with 'time'
   FILETIME file_time;
   dtaRead(h, &file_time, 8);
   vram_size = 0;
   for(int i = 0; i < num_levels; i++){
      IDirect3DSurface8 *surface;
      D3DSURFACE_DESC desc;
      D3DLOCKED_RECT lr;
      d3d_texture->GetSurfaceLevel(i, &surface);
      surface->GetDesc(&desc);
      vram_size += desc.Size;
      surface->LockRect(&lr, NULL, 0);
      dtaRead(h, lr.pBits, desc.Size);
      surface->UnlockRect();
      surface->Release();
   }
   dtaClose(h);
   return true;
}

//----------------------------

// LS3DF 0x10078670
bool ITexture::IsInit(){
   return init;
}

//----------------------------

// LS3DF 0x10078680
void ITexture::Close(){
   Unlock();
   if(flags&TEXTF_MANAGED){
      DeleteTextureFromTextureManager(this);
      managed = NULL;
      d3d_texture = NULL;
   }
   if(pixels){
      delete pixels;
      pixels = NULL;
   }
   size_x = 0;
   size_y = 0;
   format = D3DFMT_UNKNOWN;
   flags = 0;
   color_key = 0;
   vram_size = 0;
   file_name = "";
   title = 0;
   alpha_file_name = "";
   alpha_title = 0;
   m_CachedTextureList.fast_pop(this);
   m_UncachedTextureList.fast_pop(this);
   if(d3d_texture){
      d3d_texture->Release();
      d3d_texture = NULL;
   }
   init = false;
}

//----------------------------

// LS3DF 0x100787c0
void *ITexture::Lock(RECT *rc, unsigned int &pitch, unsigned short level){
   if(locked_surface)
      return NULL;
   d3d_texture->GetSurfaceLevel(level, &locked_surface);
   D3DLOCKED_RECT lr;
   locked_surface->LockRect(&lr, rc, D3DLOCK_NO_DIRTY_UPDATE);
   pitch = lr.Pitch;
   return lr.pBits;
}

//----------------------------

// LS3DF 0x10078820
void ITexture::Unlock(){
   if(locked_surface){
      locked_surface->UnlockRect();
      locked_surface->Release();
      locked_surface = NULL;
   }
}

//----------------------------

// LS3DF 0x10078850
void ITexture::UpdateToVRAM(RECT *rc){
   d3d_texture->AddDirtyRect(rc);
}

//----------------------------

// LS3DF 0x10078860
LS3D_RESULT ITexture::Preload(){
   if(m_SceneBegun){
      SetVertexFormat(VF_TLVERTEX);
      m_pD3DDevice8->SetTexture(0, d3d_texture);
      m_pD3DDevice8->DrawPrimitiveUP(D3DPT_POINTLIST, 1, &preload_vertex, sizeof(TLVERTEX));
   }else{
      m_pD3DDevice8->BeginScene();
      SetVertexFormat(VF_TLVERTEX);
      m_pD3DDevice8->SetTexture(0, d3d_texture);
      m_pD3DDevice8->DrawPrimitiveUP(D3DPT_POINTLIST, 1, &preload_vertex, sizeof(TLVERTEX));
      m_pD3DDevice8->EndScene();
   }
   return I3D_OK;
}

//----------------------------

                              //rc = NULL: the whole level
// LS3DF 0x10078940
bool ITexture::Fill(RECT *rc, unsigned int color, unsigned short level){
   unsigned int pitch;
   D3DSURFACE_DESC desc;
   if(FAILED(d3d_texture->GetLevelDesc(level, &desc)))
      return false;
   unsigned char *bits = (unsigned char*)Lock(rc, pitch, level);
   if(!bits)
      return false;
   unsigned int sx = !rc ? desc.Width : rc->right - rc->left;
   unsigned int sy = !rc ? desc.Height : rc->bottom - rc->top;
   switch(format){
   case D3DFMT_A8R8G8B8:
   case D3DFMT_X8R8G8B8:
      {
                              //bytes from the end of a row to the start of the next one
         int skip = pitch - (sx << 2);
         for(unsigned int y = sy; y; y--){
            unsigned int *dst = (unsigned int*)bits;
            for(unsigned int x = sx; x; x--)
               *dst++ = color;
            bits = (unsigned char*)dst + skip;
         }
      }
      break;
   case D3DFMT_R5G6B5:
   case D3DFMT_X1R5G5B5:
   case D3DFMT_A1R5G5B5:
   case D3DFMT_A4R4G4B4:
      {
         unsigned short *dst = (unsigned short*)bits;
         int skip = pitch - (sx << 1);
         for(unsigned int y = sy; y; y--){
            for(unsigned int x = sx; x; x--)
               *dst++ = (unsigned short)color;
            dst = (unsigned short*)((unsigned char*)dst + skip);
         }
      }
      break;
   case D3DFMT_L8:
      {
                              //as LS3DF: three planes of desc.Width * desc.Height bytes (red, green, blue of
                              // 'color'), rows without the pitch
         unsigned char *dst_r = bits;
         unsigned char *dst_g = bits + desc.Width * desc.Height;
         unsigned char *dst_b = bits + desc.Width * desc.Height * 2;
         unsigned char r = (unsigned char)(color >> 16), g = (unsigned char)(color >> 8), b = (unsigned char)color;
         for(unsigned int y = sy; y; y--){
            for(unsigned int x = sx; x; x--){
               *dst_r++ = r;
               *dst_g++ = g;
               *dst_b++ = b;
            }
         }
      }
      break;
   case D3DFMT_R8G8B8:
      {
                              //as LS3DF: red of 'color' in the first byte
         unsigned char *dst = bits;
         unsigned char r = (unsigned char)(color >> 16), g = (unsigned char)(color >> 8), b = (unsigned char)color;
         int skip = pitch - sx * 3;
         for(unsigned int y = sy; y; y--){
            for(unsigned int x = sx; x; x--){
               dst[0] = r;
               dst[1] = g;
               dst[2] = b;
               dst += 3;
            }
            dst += skip;
         }
      }
      break;
   default:
      Unlock();
      return false;
   }
   Unlock();
   d3d_texture->AddDirtyRect(rc);
   return true;
}

//----------------------------

// LS3DF 0x10078b70
bool ITexture::Draw2D(int x, int y){
   RECT rc, rc_tex, rc_scr;
   rc_tex.left = x;
   rc_tex.top = y;
   rc_tex.right = x + size_x;
   rc_tex.bottom = y + size_y;
   rc_scr.left = 0;
   rc_scr.top = 0;
   rc_scr.right = pGlobalIGraph->Scrn_sx();
   rc_scr.bottom = pGlobalIGraph->Scrn_sy();
   if(!IntersectRect(&rc, &rc_tex, &rc_scr))
      return true;
   draw_verts[0].x = (float)x;
   draw_verts[0].y = (float)y;
   draw_verts[1].x = (float)x + size_x;
   draw_verts[1].y = (float)y;
   draw_verts[2].x = (float)x;
   draw_verts[2].y = (float)y + size_y;
   draw_verts[3].x = (float)x + size_x;
   draw_verts[3].y = (float)y + size_y;
   pGlobalIGraph->SetTexture(this);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
   if(I3D_FAIL(pGlobalIGraph->DrawPrimitiveList(PT_TRIANGLESTRIP, 2, draw_verts, ST_TLVERTEX)))
      return false;
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   return true;
}

//----------------------------

// LS3DF 0x10078cf0
bool ITexture::Draw2D(RECT rc, unsigned int color0, unsigned int color1, unsigned int color2, unsigned int color3){
   RECT rc_scr, rc_clip;
   rc_scr.left = 0;
   rc_scr.top = 0;
   rc_scr.right = pGlobalIGraph->Scrn_sx();
   rc_scr.bottom = pGlobalIGraph->Scrn_sy();
   if(!IntersectRect(&rc_clip, &rc, &rc_scr))
      return true;
   draw_rect_verts[0].diffuse = color0;
   draw_rect_verts[1].diffuse = color1;
   draw_rect_verts[2].diffuse = color2;
   draw_rect_verts[3].diffuse = color3;
   draw_rect_verts[0].x = (float)rc.left;
   draw_rect_verts[0].y = (float)rc.top;
   draw_rect_verts[1].x = (float)rc.right;
   draw_rect_verts[1].y = (float)rc.top;
   draw_rect_verts[2].x = (float)rc.left;
   draw_rect_verts[2].y = (float)rc.bottom;
   draw_rect_verts[3].x = (float)rc.right;
   draw_rect_verts[3].y = (float)rc.bottom;
   pGlobalIGraph->SetTexture(this);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
   if(I3D_FAIL(pGlobalIGraph->DrawPrimitiveList(PT_TRIANGLESTRIP, 2, draw_rect_verts, ST_TLVERTEX)))
      return false;
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   return true;
}

//----------------------------

// LS3DF 0x10078e40
bool ITexture::SaveToTGA(const char *name){

   if(format == D3DFMT_DXT1 || format == D3DFMT_DXT2 || format == D3DFMT_DXT3 || format == D3DFMT_DXT4 ||
      format == D3DFMT_DXT5){
      dbgPrintf("!! ITexture::SaveToTGA() - Cannot create file %s  Compresed pixel format isn't supported", name);
      return false;
   }
   S_tga_header tga;
   memset(&tga, 0, sizeof(tga));
   tga.image_type = 2;        //uncompressed true color
   switch(format){
   case D3DFMT_A8R8G8B8:
   case D3DFMT_X8R8G8B8:
   case D3DFMT_A4R4G4B4:
      tga.bpp = 32;
      break;
   case D3DFMT_R5G6B5:
   case D3DFMT_X1R5G5B5:
   case D3DFMT_A1R5G5B5:
      tga.bpp = 16;
      break;
   case D3DFMT_R8G8B8:
                              //original bug: L8 has 1 byte per pixel, but 3 bytes per pixel are written
   case D3DFMT_L8:
      tga.bpp = 24;
      break;
   }
   tga.width = size_x;
   tga.height = size_y;

   int file_handle = dtaOpenWrite(name, 0x10000);
   if(file_handle < 0){
      dbgPrintf("!! ITexture::SaveToTGA() - Cannot create file %s", name);
      return false;
   }
   dtaWrite(file_handle, &tga, sizeof(tga));
   unsigned int pitch;
   unsigned char *src = (unsigned char*)Lock(NULL, pitch, 0);
   if(!src){
                              //original bug: the file is not closed
      dbgPrintf("!! ITexture::SaveToTGA() - Cannot lock texture");
      return false;
   }
                              //the rows of the .tga file go bottom-up
   src += (tga.height - 1) * pitch;
   switch(format){
   case D3DFMT_R5G6B5:{
                              //write as X1R5G5B5 (the lowest bit of green is lost)
      unsigned short *line = new unsigned short[tga.width];
      for(int y = tga.height; y; y--){
         for(int x = tga.width; x--; ){
            unsigned short color = ((unsigned short*)src)[x];
            line[x] = ((color >> 1) & 0x7fe0) | (color & 0x1f);
         }
         dtaWrite(file_handle, line, tga.bpp / 8 * tga.width);
         src -= pitch;
      }
      delete[] line;
   }break;

   case D3DFMT_A4R4G4B4:{
                              //write as A8R8G8B8 (each 4-bit value in the upper half of its byte)
      unsigned int *line = new unsigned int[tga.width];
      for(int y = tga.height; y; y--){
         for(int x = tga.width; x--; ){
            unsigned int color = ((unsigned short*)src)[x];
            line[x] = ((((color & 0xf000) << 4 | (color & 0xf00)) << 4 | (color & 0xf0)) << 4 | (color & 0xf))
               << 4;
         }
         dtaWrite(file_handle, line, tga.bpp / 8 * tga.width);
         src -= pitch;
      }
      delete[] line;
   }break;

   default:
      for(int y = tga.height; y; y--){
         dtaWrite(file_handle, src, tga.bpp / 8 * tga.width);
         src -= pitch;
      }
   }
   dtaClose(file_handle);
   Unlock();
   return true;
}

//----------------------------

// LS3DF 0x10079150
bool LoadImage(const char *name, unsigned int sx, unsigned int sy, unsigned int flags, void **pixels,
   void **palette, BITMAPINFOHEADER *bmi, bool mem_image, FILETIME *time, int file_handle){

   unsigned char bytes_per_pixel;
                              //read position in a memory image
   const char *mem = name;
   E_IMAGE_TYPE type;
   BITMAPFILEHEADER bf;
   unsigned char *pal = NULL;
   bool top_down = false;
   S_tga_header tga;
   BITMAPINFOHEADER bi;

   if(mem_image){
      type = IMAGE_BMP;
      bi = *(const BITMAPINFOHEADER*)mem;
      mem += sizeof(BITMAPINFOHEADER);
   }else{
                              //the type is given by the first letter of the last extension; bug of the
                              // original: a name without '.' crashes
      const char *ext = strchr(name, '.');
      for(const char *next = strchr(ext + 1, '.'); next; next = strchr(next + 1, '.'))
         ext = next;
      if(ext[1] == 't' || ext[1] == 'T')
         type = IMAGE_TGA;
      else
      if(ext[1] == 'b' || ext[1] == 'B')
         type = IMAGE_BMP;
      else
         return false;
      if(file_handle == -1){
         file_handle = dtaOpen(name, 0);
         if(file_handle == -1){
            dbgPrintf("LoadImage() - (%s) File not found !!", name);
            return false;
         }
      }
      if(time)
         dtaGetTime(file_handle, time, 0);
      switch(type){
      case IMAGE_BMP:
         if(dtaRead(file_handle, &bf, sizeof(bf)) <= 0){
            dtaClose(file_handle);
            return false;
         }
         if(dtaRead(file_handle, &bi, sizeof(bi)) <= 0){
            dtaClose(file_handle);
            return false;
         }
         break;
      case IMAGE_TGA:
         if(dtaRead(file_handle, &tga, sizeof(tga)) <= 0){
            dtaClose(file_handle);
            return false;
         }
         if(tga.id_length > 0)
            dtaSeek(file_handle, tga.id_length, 1);
         if(tga.descriptor&TGA_DESC_RIGHT_TO_LEFT)
            dbgPrintf("!! Error. Right-to-left TGA detected, but not reversed !");
         if(tga.descriptor&TGA_DESC_TOP_TO_BOTTOM)
            top_down = true;
         bi.biBitCount = tga.bpp;
         bi.biSize = sizeof(BITMAPINFOHEADER);
         bi.biClrImportant = 0;
         bi.biClrUsed = 0;
         bi.biCompression = BI_RGB;
         bi.biHeight = tga.height;
         bi.biWidth = tga.width;
                              //bytes per row (no padding)
         bi.biXPelsPerMeter = tga.bpp / 8 * tga.width;
         bi.biYPelsPerMeter = 0;
         bi.biPlanes = 1;
         bi.biSizeImage = (tga.bpp / 8 * tga.width) * tga.height;
         break;
      }
   }
   if(bi.biCompression){
      dbgPrintf("LoadImage() - (%s) Unsupported compresion :%lu!!", name, bi.biCompression);
      dtaClose(file_handle);
      return false;
   }
                              //bytes per row: .bmp rows are padded to 4 bytes
   bytes_per_pixel = bi.biBitCount / 8;
   if(type == IMAGE_BMP){
      int row_size = bytes_per_pixel * bi.biWidth;
      int row_dwords = row_size / 4;
      if(!(flags&ITC_NO_ROW_PADDING) && row_dwords * 4 != row_size)
         bi.biXPelsPerMeter = row_dwords * 4 + 4;
      else
         bi.biXPelsPerMeter = row_size;
   }

   if(!bi.biClrUsed && bi.biBitCount <= 8)
      bi.biClrUsed = 1 << bi.biBitCount;
   if(bi.biClrUsed > 0){
      pal = new unsigned char[256 * 4];
      if(!pal){
         dtaClose(file_handle);
         return false;
      }
      memset(pal, 0, 256 * 4);
      if(mem_image){
         memcpy(pal, mem, bi.biClrUsed * 4);
         mem += bi.biClrUsed * 4;
      }else{
         switch(type){
         case IMAGE_BMP:
            if(dtaRead(file_handle, pal, bi.biClrUsed * 4) != (int)(bi.biClrUsed * 4)){
               dbgPrintf("LoadImage() - (%s) Error reading palette !!", name);
               delete[] pal;
               dtaClose(file_handle);
               return false;
            }
            break;
         case IMAGE_TGA:
                              //3 bytes per entry in the file
            for(int i = 0; i < (int)bi.biClrUsed; i++){
               if(dtaRead(file_handle, pal + i * 4, 3) != 3){
                  dbgPrintf("LoadImage() - (%s) Error reading palette !!", name);
                  delete[] pal;
                  dtaClose(file_handle);
                  return false;
               }
            }
            break;
         }
      }
      *palette = pal;
   }else
      *palette = NULL;

   unsigned int size = bi.biXPelsPerMeter * bi.biHeight;
   unsigned char *data = new unsigned char[size];
   if(!data){
      delete[] pal;
      dtaClose(file_handle);
      return false;
   }
   if(mem_image)
      memcpy(data, mem, size);
   else{
      if(dtaRead(file_handle, data, size) != (int)size){
         dbgPrintf("LoadImage() - (%s) Error reading bitmap !!", name);
         delete[] data;
         delete[] pal;
         dtaClose(file_handle);
         return false;
      }
      dtaClose(file_handle);
   }

                              //make the rows bottom-up
   if(top_down){
      unsigned char *line = new unsigned char[bi.biXPelsPerMeter];
      if(!line){
         delete[] data;
         delete[] pal;
         return false;
      }
      unsigned char *top = data, *bottom = data + (bi.biHeight - 1) * bi.biXPelsPerMeter;
      for(int i = bi.biHeight / 2; i--; ){
         memcpy(line, top, bi.biXPelsPerMeter);
         memcpy(top, bottom, bi.biXPelsPerMeter);
         memcpy(bottom, line, bi.biXPelsPerMeter);
         bottom -= bi.biXPelsPerMeter;
         top += bi.biXPelsPerMeter;
      }
      delete[] line;
   }

                              //scale to sx * sy (nearest pixel; rows without padding)
   if(sx && sy && (sx != (unsigned int)bi.biWidth || sy != (unsigned int)bi.biHeight)){
      unsigned int new_pitch = bytes_per_pixel * sx;
      unsigned int new_size = new_pitch * sy;
      unsigned char *resized = new unsigned char[new_size];
      if(!resized){
         delete[] data;
         delete[] pal;
         return false;
      }
      float scale_x = (float)bi.biWidth / sx;
      int pitch = bi.biXPelsPerMeter;
      float scale_y = (float)bi.biHeight / sy;
      unsigned char *dst = resized;
      for(int y = 0; y < (int)sy; y++){
         for(int x = 0; x < (int)sx; x++){
            memcpy(dst, data + (int)(y * scale_y) * pitch + (int)(x * scale_x) * bytes_per_pixel, bytes_per_pixel);
            dst += bytes_per_pixel;
         }
      }
      delete[] data;
      *pixels = resized;
      if(bmi){
         bi.biWidth = sx;
         bi.biHeight = sy;
         bi.biSizeImage = new_size;
         bi.biXPelsPerMeter = new_pitch;
         *bmi = bi;
      }
      return true;
   }
   if(bmi)
      *bmi = bi;
   *pixels = data;
   return true;
}

//----------------------------
                              //color error carried to a pixel by the dithering in m_Convert
struct S_dither_error{
   float r, g, b, a;
};

// LS3DF 0x100798c0
bool ITexture::m_Convert(unsigned char *src, IDirect3DSurface8 *dst, unsigned int sx, unsigned int sy, int format){

                              //errors of the pixels: sy + 1 rows of sx + 2 (one more on each side)
   S_dither_error *err = NULL;
   if(!format && (flags&ITC_DITHER)){
      err = new S_dither_error[(sx + 2) * (sy + 1)];
      if(sx <= 1024 && sy <= 1024)
                              //<< 4: sizeof(S_dither_error) (that form gives other code)
         memset(err, 0, ((sx + 2) * (sy + 1)) << 4);
      else{
         for(unsigned int i = (sx + 2) * (sy + 1); i--; ){
            err[i].r = 0.0f;
            err[i].g = 0.0f;
            err[i].b = 0.0f;
            err[i].a = 0.0f;
         }
      }
   }
   D3DSURFACE_DESC desc;
   dst->GetDesc(&desc);
   D3DLOCKED_RECT lr;
   dst->LockRect(&lr, NULL, 0);

                              //__asm: the loops without dithering are hand-written in LS3DF (push/pop of the
                              // row counter, 16-bit registers)
   switch(desc.Format){
   case D3DFMT_A4R4G4B4:
      {
         unsigned short *bits = (unsigned short*)lr.pBits;
                              //bytes from the end of a row to the start of the next one
         int line_skip = lr.Pitch - sx * 2;
         if(!(flags&ITC_DITHER)){
            __asm{
               mov esi, src
               mov edi, bits
               mov ebx, sx
               mov ecx, sy
            row_4444:
               push ecx
               mov ecx, ebx
            pixel_4444:
               movzx dx, byte ptr [esi]
               and dl, 0xf0
               shl dx, 8
               inc esi
               movzx ax, byte ptr [esi]
               and al, 0xf0
               shl ax, 4
               add dx, ax
               inc esi
               movzx ax, byte ptr [esi]
               and al, 0xf0
               add dx, ax
               inc esi
               movzx eax, byte ptr [esi]
               shr al, 4
               add dl, al
               mov [edi], dx
               inc esi
               add edi, 2
               dec ecx
               jnz pixel_4444
               add edi, line_skip
               pop ecx
               dec ecx
               jnz row_4444
            }
         }else{
                              //in pixels
            int pitch = lr.Pitch >> 1;
                              //bug of the original: the error is taken modulo 8, not 16
            for(int y = 0; y < (int)sy; y++){
               for(int x = 0; x < (int)sx; x++){
                  S_dither_error &below_left = err[(sx + 2) * (y + 1) + x];
                              //error of pixel (x, y) at (sx + 2) * y + x + 1; the pointer moves past b at
                              // the end of the loop (LS3DF's order)
                  float a = *src++ + err[(sx + 2) * y + x + 1].a;
                  float r = *src++ + err[(sx + 2) * y + x + 1].r;
                  float g = *src++ + err[(sx + 2) * y + x + 1].g;
                  float b = *src + err[(sx + 2) * y + x + 1].b;
                  float err_a = (float)fmod(a, 8.0) / 16;
                  float err_r = (float)fmod(r, 8.0) / 16;
                  float err_g = (float)fmod(g, 8.0) / 16;
                  float err_b = (float)fmod(b, 8.0) / 16;
                              //Floyd-Steinberg: 7/16 to the right, 3/16, 5/16 and 1/16 to the next row
                  err[(sx + 2) * y + x + 2].a += err_a * 7;
                  err[(sx + 2) * y + x + 2].r += err_r * 7;
                  err[(sx + 2) * y + x + 2].g += err_g * 7;
                  err[(sx + 2) * y + x + 2].b += err_b * 7;
                  below_left.a += err_a * 3;
                  below_left.r += err_r * 3;
                  below_left.g += err_g * 3;
                  below_left.b += err_b * 3;
                  err[(sx + 2) * (y + 1) + x + 1].a += err_a * 5;
                  err[(sx + 2) * (y + 1) + x + 1].r += err_r * 5;
                  err[(sx + 2) * (y + 1) + x + 1].g += err_g * 5;
                  err[(sx + 2) * (y + 1) + x + 1].b += err_b * 5;
                  err[(sx + 2) * (y + 1) + x + 2].a += err_a;
                  err[(sx + 2) * (y + 1) + x + 2].r += err_r;
                  err[(sx + 2) * (y + 1) + x + 2].g += err_g;
                  err[(sx + 2) * (y + 1) + x + 2].b += err_b;
                  if(a > 255.0f) a = 255.0f;
                  if(r > 255.0f) r = 255.0f;
                  if(g > 255.0f) g = 255.0f;
                  if(b > 255.0f) b = 255.0f;
                  bits[y * pitch + x] = (unsigned short)(((FloatToInt(a) & 0xf0) << 8) | ((FloatToInt(r) & 0xf0) << 4) |
                     (FloatToInt(g) & 0xf0) | ((FloatToInt(b) & 0xf0) >> 4));
                  src++;
               }
            }
         }
      }
      break;

   case D3DFMT_R5G6B5:
      {
         unsigned short *bits = (unsigned short*)lr.pBits;
         int line_skip = lr.Pitch - sx * 2;
         if(!(flags&ITC_DITHER)){
            __asm{
               mov esi, src
               mov edi, bits
               mov ebx, sx
               mov ecx, sy
            row_565:
               push ecx
               mov ecx, ebx
            pixel_565:
               inc esi
               movzx dx, byte ptr [esi]
               and dl, 0xf8
               shl dx, 8
               inc esi
               movzx ax, byte ptr [esi]
               and al, 0xfc
               shl ax, 3
               add dx, ax
               inc esi
               movzx eax, byte ptr [esi]
               shr al, 3
               add dl, al
               mov [edi], dx
               inc esi
               add edi, 2
               dec ecx
               jnz pixel_565
               add edi, line_skip
               pop ecx
               dec ecx
               jnz row_565
            }
         }else{
            int pitch = lr.Pitch >> 1;
            for(int y = 0; y < (int)sy; y++){
               for(int x = 0; x < (int)sx; x++){
                  S_dither_error &below_left = err[(sx + 2) * (y + 1) + x];
                              //alpha is not used
                  src++;
                  float r = *src++ + err[(sx + 2) * y + x + 1].r;
                  float g = *src++ + err[(sx + 2) * y + x + 1].g;
                  float b = *src + err[(sx + 2) * y + x + 1].b;
                  float err_r = (float)fmod(r, 8.0) / 16;
                  float err_g = (float)fmod(g, 4.0) / 16;
                  float err_b = (float)fmod(b, 8.0) / 16;
                  err[(sx + 2) * y + x + 2].r += err_r * 7;
                  err[(sx + 2) * y + x + 2].g += err_g * 7;
                  err[(sx + 2) * y + x + 2].b += err_b * 7;
                  below_left.r += err_r * 3;
                  below_left.g += err_g * 3;
                  below_left.b += err_b * 3;
                  err[(sx + 2) * (y + 1) + x + 1].r += err_r * 5;
                  err[(sx + 2) * (y + 1) + x + 1].g += err_g * 5;
                  err[(sx + 2) * (y + 1) + x + 1].b += err_b * 5;
                  err[(sx + 2) * (y + 1) + x + 2].r += err_r;
                  err[(sx + 2) * (y + 1) + x + 2].g += err_g;
                  err[(sx + 2) * (y + 1) + x + 2].b += err_b;
                  if(r > 255.0f) r = 255.0f;
                  if(g > 255.0f) g = 255.0f;
                  if(b > 255.0f) b = 255.0f;
                  bits[y * pitch + x] = (unsigned short)(((FloatToInt(r) & 0xf8) << 8) | ((FloatToInt(g) & 0xfc) << 3) |
                     ((FloatToInt(b) & 0xf8) >> 3));
                  src++;
               }
            }
         }
      }
      break;

   case D3DFMT_X1R5G5B5:
   case D3DFMT_A1R5G5B5:
      {
         unsigned short *bits = (unsigned short*)lr.pBits;
         int line_skip = lr.Pitch - sx * 2;
         if(!(flags&ITC_DITHER)){
            __asm{
               mov esi, src
               mov edi, bits
               mov ebx, sx
               mov ecx, sy
            row_1555:
               push ecx
               mov ecx, ebx
            pixel_1555:
               movzx dx, byte ptr [esi]
               and dl, 0x80
               shl dx, 8
               inc esi
               movzx ax, byte ptr [esi]
               and al, 0xf8
               shl ax, 7
               add dx, ax
               inc esi
               movzx ax, byte ptr [esi]
               and al, 0xf8
               shl ax, 2
               add dx, ax
               inc esi
               movzx eax, byte ptr [esi]
               shr al, 3
               add dl, al
               mov [edi], dx
               inc esi
               add edi, 2
               dec ecx
               jnz pixel_1555
               add edi, line_skip
               pop ecx
               dec ecx
               jnz row_1555
            }
         }else{
            int pitch = lr.Pitch >> 1;
            for(int y = 0; y < (int)sy; y++){
               for(int x = 0; x < (int)sx; x++){
                  S_dither_error &below_left = err[(sx + 2) * (y + 1) + x];
                  float a = *src++ + err[(sx + 2) * y + x + 1].a;
                  float r = *src++ + err[(sx + 2) * y + x + 1].r;
                  float g = *src++ + err[(sx + 2) * y + x + 1].g;
                  float b = *src + err[(sx + 2) * y + x + 1].b;
                  float err_a = (float)fmod(a, 128.0) / 16;
                  float err_r = (float)fmod(r, 8.0) / 16;
                  float err_g = (float)fmod(g, 8.0) / 16;
                  float err_b = (float)fmod(b, 8.0) / 16;
                  err[(sx + 2) * y + x + 2].a += err_a * 7;
                  err[(sx + 2) * y + x + 2].r += err_r * 7;
                  err[(sx + 2) * y + x + 2].g += err_g * 7;
                  err[(sx + 2) * y + x + 2].b += err_b * 7;
                  below_left.a += err_a * 3;
                  below_left.r += err_r * 3;
                  below_left.g += err_g * 3;
                  below_left.b += err_b * 3;
                  err[(sx + 2) * (y + 1) + x + 1].a += err_a * 5;
                  err[(sx + 2) * (y + 1) + x + 1].r += err_r * 5;
                  err[(sx + 2) * (y + 1) + x + 1].g += err_g * 5;
                  err[(sx + 2) * (y + 1) + x + 1].b += err_b * 5;
                  err[(sx + 2) * (y + 1) + x + 2].a += err_a;
                  err[(sx + 2) * (y + 1) + x + 2].r += err_r;
                  err[(sx + 2) * (y + 1) + x + 2].g += err_g;
                  err[(sx + 2) * (y + 1) + x + 2].b += err_b;
                  if(a > 255.0f) a = 255.0f;
                  if(r > 255.0f) r = 255.0f;
                  if(g > 255.0f) g = 255.0f;
                  if(b > 255.0f) b = 255.0f;
                  bits[y * pitch + x] = (unsigned short)(((FloatToInt(a) & 0x80) << 8) | ((FloatToInt(r) & 0xf8) << 7) |
                     ((FloatToInt(g) & 0xf8) << 2) | ((FloatToInt(b) & 0xf8) >> 3));
                  src++;
               }
            }
         }
      }
      break;

   case D3DFMT_A8R8G8B8:
      {
         unsigned int *bits = (unsigned int*)lr.pBits;
         int line_skip = lr.Pitch - sx * 4;
         __asm{
            mov esi, src
            mov edi, bits
            mov ebx, sx
            mov ecx, sy
         row_8888:
            push ecx
            mov ecx, ebx
         pixel_8888:
            movzx edx, byte ptr [esi]
            shl edx, 24
            inc esi
            movzx eax, byte ptr [esi]
            shl eax, 16
            add edx, eax
            inc esi
            movzx eax, byte ptr [esi]
            shl eax, 8
            add edx, eax
            inc esi
            movzx eax, byte ptr [esi]
            add edx, eax
            mov [edi], edx
            inc esi
            add edi, 4
            dec ecx
            jnz pixel_8888
            add edi, line_skip
            pop ecx
            dec ecx
            jnz row_8888
         }
      }
      break;

   case D3DFMT_L8:
      {
                              //R, G and B as three planes of sx * sy bytes; the pitch is not used (as in
                              // LS3DF)
         unsigned char *dst_r = (unsigned char*)lr.pBits;
         unsigned char *dst_g = dst_r + sx * sy;
         unsigned char *dst_b = dst_r + sx * sy * 2;
         for(unsigned int y = sy; y--; ){
            for(unsigned int x = sx; x--; ){
               *dst_r = src[1];
               *dst_g = src[2];
               *dst_b = src[3];
               dst_r++;
               dst_g++;
               dst_b++;
               src += 4;
            }
         }
      }
      break;
   }
   dst->UnlockRect();
   delete[] err;
   return true;
}

//----------------------------

// LS3DF 0x1007a380
bool CompressTexture(const char *name, int format, IDirect3DSurface8 *src, IDirect3DSurface8 *dst){
   float weights[3] = { 0.3086f, 0.6094f, 0.082f };   //luminance weights of R, G, B
   D3DSURFACE_DESC desc;
   if(FAILED(src->GetDesc(&desc)))
      return false;
   D3DLOCKED_RECT src_rect, dst_rect;
   if(FAILED(src->LockRect(&src_rect, NULL, D3DLOCK_READONLY)))
      return false;
   if(FAILED(dst->LockRect(&dst_rect, NULL, 0)))
      return false;

   DDSURFACEDESC src_desc, dst_desc;
   unsigned long type = S3TC_ENCODE_RGB_FULL | S3TC_ENCODE_ALPHA_NONE;
   src_desc.dwSize = sizeof(DDSURFACEDESC);
   src_desc.dwFlags = DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_LPSURFACE | DDSD_PIXELFORMAT;
   src_desc.dwWidth = desc.Width;
   src_desc.dwHeight = desc.Height;
   src_desc.lPitch = src_rect.Pitch;
   src_desc.lpSurface = src_rect.pBits;
   src_desc.ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
   switch(format){
   case CT_FORMAT_A1R5G5B5_OPAQUE:
      src_desc.ddpfPixelFormat.dwRBitMask = 0x7c00;
      src_desc.ddpfPixelFormat.dwGBitMask = 0x3e0;
      src_desc.ddpfPixelFormat.dwBBitMask = 0x1f;
      src_desc.ddpfPixelFormat.dwRGBAlphaBitMask = 0x8000;
      src_desc.ddpfPixelFormat.dwFlags = DDPF_RGB | DDPF_ALPHAPIXELS;
      src_desc.ddpfPixelFormat.dwRGBBitCount = 16;
      break;
   case CT_FORMAT_A1R5G5B5:
      type = S3TC_ENCODE_RGB_ALPHA_COMPARE;
      src_desc.ddpfPixelFormat.dwRBitMask = 0x7c00;
      src_desc.ddpfPixelFormat.dwGBitMask = 0x3e0;
      src_desc.ddpfPixelFormat.dwBBitMask = 0x1f;
      src_desc.ddpfPixelFormat.dwRGBAlphaBitMask = 0x8000;
      src_desc.ddpfPixelFormat.dwFlags = DDPF_RGB | DDPF_ALPHAPIXELS;
      src_desc.ddpfPixelFormat.dwRGBBitCount = 16;
      break;
   case CT_FORMAT_A4R4G4B4:
      type = S3TC_ENCODE_ALPHA_EXPLICIT;
      src_desc.ddpfPixelFormat.dwRBitMask = 0xf00;
      src_desc.ddpfPixelFormat.dwGBitMask = 0xf0;
      src_desc.ddpfPixelFormat.dwBBitMask = 0xf;
      src_desc.ddpfPixelFormat.dwRGBAlphaBitMask = 0xf000;
      src_desc.ddpfPixelFormat.dwFlags = DDPF_RGB | DDPF_ALPHAPIXELS;
      src_desc.ddpfPixelFormat.dwRGBBitCount = 16;
      break;
   }
   dst_desc.dwSize = sizeof(DDSURFACEDESC);
   if(m_InitDesc.flags&IGINIT_VERBOSE)
      pGlobalIGraph->SetAppNameDebug("Compressing texture %s [%ix%i]", name, desc.Width, desc.Height);
   S3TCencode(&src_desc, NULL, &dst_desc, dst_rect.pBits, type, weights);
   if(m_InitDesc.flags&IGINIT_VERBOSE)
      pGlobalIGraph->SetAppNameDebug("");
   src->UnlockRect();
   dst->UnlockRect();
   return true;
}

                              //defined here: LS3DF has their initializers before ReleaseAllManagedTextures
// LS3DF 0x1007a570 `dynamic initializer for 'm_ManagedTextureList''
C_list<MANAGED_TEXTURE*> m_ManagedTextureList(0x400);  //LS3DF 0x101c628c
// LS3DF 0x1007a5c0 `dynamic initializer for 'm_CreatedTextureList''
C_list<CREATED_TEXTURE> m_CreatedTextureList[3];  //LS3DF 0x101c61c8

//----------------------------

// LS3DF 0x1007a610
void ReleaseAllManagedTextures(){
   EnterCriticalSection(&m_TextureManagerCriticalSection);
   int i;
   for(i = 0; i < 3; i++){
      C_list<CREATED_TEXTURE> &l = m_CreatedTextureList[i];
      for(int j = l.size(); j--; ){
         ITexture *tex = l[j].texture;
         if(tex){
            tex->flags &= ~TEXTF_CREATED;
            l[j].texture = NULL;
         }
      }
   }
   LeaveCriticalSection(&m_TextureManagerCriticalSection);
   for(i = 0; i < 3; i++){
      CREATED_TEXTURE &sys = m_SysMemTexture[i];
      if(sys.surface){
         sys.surface->Release();
         sys.surface = NULL;
      }
      if(sys.d3d_texture){
         sys.d3d_texture->Release();
         sys.d3d_texture = NULL;
      }
      C_list<CREATED_TEXTURE> &l = m_CreatedTextureList[i];
      for(int j = l.size(); j--; ){
         l[j].surface->Release();
         l[j].d3d_texture->Release();
      }
      l.clear();
      m_CurrentAllocatedVRAM[i] = 0;
   }
}

//----------------------------

                              //add a new video memory texture to m_CreatedTextureList[size_class] (name ours;
                              // inlined into its two callers)
static CREATED_TEXTURE *CreateVideoTexture(int size_class, D3DFORMAT format){
   C_list<CREATED_TEXTURE> &l = m_CreatedTextureList[size_class];
   CREATED_TEXTURE *ct = l.push_back();
   l.touch_reserved();        //invented, no code (see C_list::touch_reserved)
   m_pD3DDevice8->CreateTexture(m_TextureLevelSize[size_class], m_TextureLevelSize[size_class], 1, 0, format,
      D3DPOOL_DEFAULT, &ct->d3d_texture);
   ct->d3d_texture->GetSurfaceLevel(0, &ct->surface);
   ct->surface->GetDesc(&ct->desc);
   ct->texture = NULL;
   m_CurrentAllocatedVRAM[size_class] += ct->desc.Size;
   return ct;
}

//----------------------------

// LS3DF 0x1007a710
void CreateAllManagedTextures(unsigned int flags){
   ReleaseAllManagedTextures();
   D3DFORMAT format = ((flags&IGINIT_DXT_TEXTURES) && m_DXTTexturePixelFormat) ? m_DXTTexturePixelFormat :
      m_TexturePixelFormat;
   for(int i = 0; i < 3; i++){
      m_CreatedTextureList[i].set_grow(0x400);
      m_pD3DDevice8->CreateTexture(m_TextureLevelSize[i], m_TextureLevelSize[i], 1, 0, format, D3DPOOL_SYSTEMMEM,
         &m_SysMemTexture[i].d3d_texture);
      m_SysMemTexture[i].d3d_texture->GetSurfaceLevel(0, &m_SysMemTexture[i].surface);
      m_SysMemTexture[i].surface->GetDesc(&m_SysMemTexture[i].desc);
      m_SysMemTexture[i].texture = NULL;
      while(m_MaxAllocatedVRAM[i] > m_CurrentAllocatedVRAM[i])
         CreateVideoTexture(i, format);
   }
   m_ManagedTextureList.reserve(0x1000);
}

//----------------------------

// LS3DF 0x1007a910
bool ITexture::IsAvailable(){
   if(!(flags&TEXTF_MANAGED))
      return true;
   EnterCriticalSection(&m_TextureManagerCriticalSection);
   managed->last_use = m_TotalFrameCounter;
   if(flags&TEXTF_CREATED){
      LeaveCriticalSection(&m_TextureManagerCriticalSection);
      return true;
   }
   if(!(flags&TEXTF_REQUESTED) && m_CurrentRingCnt < 256){
      m_RequestRingArray[m_CurrentRingEnd] = this;
      if(++m_CurrentRingEnd >= 256)
         m_CurrentRingEnd = 0;
      m_CurrentRingCnt++;
      flags |= TEXTF_REQUESTED;
   }
   LeaveCriticalSection(&m_TextureManagerCriticalSection);
   return false;
}

//----------------------------

// LS3DF 0x1007a9b0
DWORD WINAPI TextureManagerProc(void *param){
   while(m_TextureManagerThreadCanRun){
      if(!m_CurrentRingCnt)
         Sleep(0);
      else{
         EnterCriticalSection(&m_TextureManagerCriticalSection);
                              //skip the requests that are not used anymore
         ITexture *tex;
         for(; m_CurrentRingCnt > 0; m_CurrentRingCnt--){
            tex = m_RequestRingArray[m_CurrentRingStart];
            if(tex){
               if(tex->managed->last_use + 1 >= m_TotalFrameCounter)
                  break;
               tex->flags &= ~TEXTF_REQUESTED;
            }
            if(++m_CurrentRingStart >= 256)
               m_CurrentRingStart = 0;
         }
         if(!m_CurrentRingCnt){
            LeaveCriticalSection(&m_TextureManagerCriticalSection);
            continue;
         }
         ++tex->ref;
         LeaveCriticalSection(&m_TextureManagerCriticalSection);

         MANAGED_TEXTURE *mt = tex->managed;
         int size_class = mt->name_digit;
                              //find a free texture or the one not used for the longest time
         int index = 0;
         CREATED_TEXTURE *ct = NULL;  //NULL: use the one at 'index'
         ITexture *first_used = m_CreatedTextureList[size_class][0].texture;
         if(first_used){
            EnterCriticalSection(&m_TextureManagerCriticalSection);
            unsigned int oldest_use = first_used->managed->last_use;
            for(int i = 1; i < m_CreatedTextureList[size_class].size(); i++){
               ITexture *used = m_CreatedTextureList[size_class][i].texture;
               if(!used){
                  oldest_use = 0;
                  index = i;
                  break;
               }
               if(used->managed->last_use < oldest_use){
                  oldest_use = used->managed->last_use;
                  index = i;
               }
            }
            if(oldest_use >= m_TotalFrameCounter - 1){
                              //all are in use: create a new one
               LeaveCriticalSection(&m_TextureManagerCriticalSection);
               D3DFORMAT format = mt->format;
               ct = CreateVideoTexture(size_class, format);
            }else{
                              //take it from its texture
               ITexture *used = m_CreatedTextureList[size_class][index].texture;
               if(used){
                  used->d3d_texture = NULL;
                  used->flags &= ~(TEXTF_REQUESTED | TEXTF_CREATED);
               }
               LeaveCriticalSection(&m_TextureManagerCriticalSection);
            }
         }
         if(!ct)
            ct = &m_CreatedTextureList[size_class][index];
                              //read the cache file into the system memory texture, then copy it to video
                              // memory
         D3DLOCKED_RECT lr;
         m_SysMemTexture[size_class].surface->LockRect(&lr, NULL, 0);
         tex->size_x = (unsigned short)ct->desc.Width;
         tex->size_y = (unsigned short)ct->desc.Height;
         int h = dtaOpen(mt->cache_name, 0);
                              //skip the header: magic, version, size, file time
         dtaSeek(h, 4 + 2 + 8 + 8, SEEK_CUR);
         dtaRead(h, lr.pBits, ct->desc.Size);
         dtaClose(h);
         m_SysMemTexture[size_class].surface->UnlockRect();
         m_pD3DDevice8->UpdateTexture(m_SysMemTexture[size_class].d3d_texture, ct->d3d_texture);

         EnterCriticalSection(&m_TextureManagerCriticalSection);
         ct->texture = tex;
         tex->d3d_texture = ct->d3d_texture;
         tex->flags = (tex->flags & ~(TEXTF_REQUESTED | TEXTF_CREATED)) | TEXTF_CREATED;
         tex->Release();
         if(++m_CurrentRingStart >= 256)
            m_CurrentRingStart = 0;
         m_CurrentRingCnt--;
         LeaveCriticalSection(&m_TextureManagerCriticalSection);
         Sleep(0);
      }
   }
   return 0;
}

//----------------------------

// LS3DF 0x1007ad20
bool AddTextureToTextureManager(ITexture *tex, const char *name, unsigned int flags){
   MANAGED_TEXTURE *mt = new MANAGED_TEXTURE;
   mt->texture = tex;
   mt->last_use = 0;
   char buf[256];
   int size;
   if((flags&ITC_DXT) && m_DXTTexturePixelFormat){
      mt->format = m_DXTTexturePixelFormat;
      int len = strlen(name) - 4;
      strncpy(buf, name, len);
      mt->name_digit = name[len - 1] - '0';
      buf[len] = 0;
      strncat(buf, "_1.DX1", 7);
      size = len + 7;
   }else{
      int len = strlen(name) - 4;
      strncpy(buf, name, len);
      mt->name_digit = name[len - 1] - '0';
      buf[len] = 0;
      strncat(buf, "_1.565", 7);
      mt->format = m_TexturePixelFormat;
      size = len + 7;
                              //"_5.565" for other formats than R5G6B5
      if(m_TexturePixelFormat != D3DFMT_R5G6B5)
         buf[len + 1] = '5';
   }
   mt->cache_name = new char[size];
   if(!mt->cache_name){
      delete mt;
      dbgPrintf("AddTextureToTextureManager() - ERROR! Memory low !!!");
      return false;
   }
   strncpy(mt->cache_name, buf, size);
   tex->d3d_texture = NULL;
   tex->managed = mt;
   m_ManagedTextureList.push_back(mt);
   return true;
}

//----------------------------

// LS3DF 0x1007aee0
bool DeleteTextureFromTextureManager(ITexture *tex){
   EnterCriticalSection(&m_TextureManagerCriticalSection);
   for(int i = m_ManagedTextureList.size(); i--; ){
      if(m_ManagedTextureList[i]->texture == tex){
         if(m_CurrentRingCnt > 0 && (tex->flags&TEXTF_REQUESTED)){
            for(ITexture **p = m_RequestRingArray + 256; p != m_RequestRingArray; ){
               if(*--p == tex)
                  *p = NULL;
            }
         }
         delete[] m_ManagedTextureList[i]->cache_name;
         delete m_ManagedTextureList[i];
         m_ManagedTextureList.fast_remove(i);
         break;
      }
   }
   if(tex->flags&TEXTF_CREATED){
      for(int k = 0; k < 3; k++){
         C_list<CREATED_TEXTURE> &l = m_CreatedTextureList[k];
         for(int j = l.size(); j--; ){
            if(l[j].texture == tex)
               l[j].texture = NULL;
         }
      }
   }
   tex->flags &= ~(TEXTF_CREATED | TEXTF_REQUESTED);
   LeaveCriticalSection(&m_TextureManagerCriticalSection);
   return true;
}

//----------------------------

// LS3DF 0x1007afe0
void CloseTextureManager(){
   EnterCriticalSection(&m_TextureManagerCriticalSection);
   for(int k = 0; k < 3; k++){
      C_list<CREATED_TEXTURE> &l = m_CreatedTextureList[k];
      for(int j = l.size(); j--; ){
         ITexture *tex = l[j].texture;
         if(tex){
            tex->flags &= ~TEXTF_CREATED;
            l[j].texture = NULL;
         }
      }
   }
   LeaveCriticalSection(&m_TextureManagerCriticalSection);
}
