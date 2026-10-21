#include "IGraph\ITexture.h"
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "s3tc\s3_intrf.h"

                              //texture manager; names from LS3D publics
ITexture *m_RequestRingArray[256];  //LS3DF 0x101c5dc8
C_list<CREATED_TEXTURE> m_CreatedTextureList[3];  //LS3DF 0x101c61c8
                              //system memory copy of each size class (LS3DF 0x101c6208; not in LS3D, name is
                              // a guess)
CREATED_TEXTURE m_SysMemTexture[3];
C_list<MANAGED_TEXTURE*> m_ManagedTextureList(0x400);  //LS3DF 0x101c628c
int m_CurrentRingStart;            //LS3DF 0x101c629c
int m_CurrentRingEnd;              //LS3DF 0x101c62a0
int m_CurrentRingCnt;              //LS3DF 0x101c62a4
int m_CurrentAllocatedVRAM[3];     //LS3DF 0x101c62a8, bytes in m_CreatedTextureList[i]
                              //per size class: bytes to allocate, texture size
int m_MaxAllocatedVRAM[3] = { 0x100000, 0x100000, 0x100000 };  //LS3DF 0x100aae58
int m_TextureLevelSize[3] = { 256, 128, 64 };  //LS3DF 0x100aae64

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

//----------------------------

// LS3DF 0x10075c10
ITexture::ITexture(){
   uid = 0;
   init = false;
   d3d_texture = NULL;
   locked_surface = NULL;
   ref = 1;
   pixels = NULL;
   unknown_44 = 0;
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
   Close();
   if(src && src->init){
      flags = src->flags;
      create_flags = src->create_flags;
      file_name = src->file_name;
      unknown_1c = src->unknown_1c;
      alpha_file_name = src->alpha_file_name;
      unknown_24 = src->unknown_24;
      size_x = src->size_x;
      size_y = src->size_y;
      unknown_38 = src->unknown_38;
      if(src->pixels){
         pixels = new unsigned int[size_x * size_y];
         if(!pixels)
            return I3DERR_OUTOFMEM;
         memcpy(pixels, src->pixels, size_x * size_y * 4);
      }
      num_levels = src->num_levels;
      unknown_44 = src->unknown_44;

      D3DSURFACE_DESC desc;
      IDirect3DSurface8 *dst_surface, *src_surface;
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
   unknown_38 = 0;
   unknown_44 = 0;
   file_name = "";
   unknown_1c = 0;
   alpha_file_name = "";
   unknown_24 = 0;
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

//not 100%: the list pointer in ebx points to m_CreatedTextureList[i].grow (LS3DF: .reserved), so the member
// offsets differ (73 bytes)
// LS3DF 0x1007a710
void CreateAllManagedTextures(unsigned int flags){
   ReleaseAllManagedTextures();
   D3DFORMAT format = ((flags&IGINIT_DXT_TEXTURES) && m_DXTTexturePixelFormat) ? m_DXTTexturePixelFormat :
      m_TexturePixelFormat;
   for(int i = 0; i < 3; i++){
      CREATED_TEXTURE &sys = m_SysMemTexture[i];
      C_list<CREATED_TEXTURE> &l = m_CreatedTextureList[i];
      l.set_grow(0x400);
      m_pD3DDevice8->CreateTexture(m_TextureLevelSize[i], m_TextureLevelSize[i], 1, 0, format, D3DPOOL_SYSTEMMEM,
         &sys.d3d_texture);
      sys.d3d_texture->GetSurfaceLevel(0, &sys.surface);
      sys.surface->GetDesc(&sys.desc);
      sys.texture = NULL;
      while(m_MaxAllocatedVRAM[i] > m_CurrentAllocatedVRAM[i]){
         CREATED_TEXTURE *ct = l.push_back();
         m_pD3DDevice8->CreateTexture(m_TextureLevelSize[i], m_TextureLevelSize[i], 1, 0, format,
            D3DPOOL_DEFAULT, &ct->d3d_texture);
         ct->d3d_texture->GetSurfaceLevel(0, &ct->surface);
         ct->surface->GetDesc(&ct->desc);
         ct->texture = NULL;
         m_CurrentAllocatedVRAM[i] += ct->desc.Size;
      }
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

// LS3DF 0x1007ad20
bool AddTextureToTextureManager(ITexture *tex, const char *name, unsigned int flags){
   MANAGED_TEXTURE *mt = new MANAGED_TEXTURE;
   mt->texture = tex;
   mt->last_use = 0;
   char buf[256];
   int size;
   if((flags&TEXTCF_DXT) && m_DXTTexturePixelFormat){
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
