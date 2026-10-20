#include <windows.h>
#include <streams.h>
#include "IGraph\IShow.h"

//----------------------------
                              //CLSID of the renderer (the value of the DirectX SDK sample Texture3D)
struct __declspec(uuid("{71771540-2017-11cf-ae26-0020afd79767}")) CLSID_TextureRenderer;

//----------------------------
                              //DirectShow renderer that gives the video frames to IShow (based on the DirectX SDK
                              // sample Texture3D)
class CTextureRenderer: public CBaseVideoRenderer{
public:
   LONG vid_width;            //+0x160, video size (members of the SDK sample: m_lVidWidth, ...)
   LONG vid_height;
   LONG vid_pitch;
   IBaseFilter *sound_renderer;  //+0x16c, made by IShow::m_CreateCTextureRenderer for the audio stream
   IShow *show;               //+0x170, owner
   int unknown_174;           //set to 0 by the constructor

   CTextureRenderer(LPUNKNOWN unk, HRESULT *hr):
      CBaseVideoRenderer(__uuidof(CLSID_TextureRenderer), NAME("Texture Renderer"), unk, hr)
   {
      *hr = S_OK;
      unknown_174 = 0;
      sound_renderer = NULL;
   }
   ~CTextureRenderer();

   HRESULT CheckMediaType(const CMediaType *media_type);
   HRESULT SetMediaType(const CMediaType *media_type);
   HRESULT DoRenderSample(IMediaSample *sample);
};
                              //CBaseVideoRenderer's IUnknown methods come from DECLARE_IUNKNOWN in the SDK's
                              // renbase.h; VC6 emits them with the vtable of CTextureRenderer
// LS3DF 0x10075860 CBaseVideoRenderer::QueryInterface
// LS3DF 0x10075870 CBaseVideoRenderer::AddRef
// LS3DF 0x10075880 CBaseVideoRenderer::Release

//----------------------------

// LS3DF 0x100740e0
bool IShow::IsInit(){
   return init;
}

//----------------------------

// LS3DF 0x10074640
LS3D_RESULT IShow::GetRect(RECT *rc){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   *rc = rect;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074af0
REGION_STRUCT *IShow::GetRegions(){
   Sleep(0);
   return regions;
}

//----------------------------

// LS3DF 0x10075400
CTextureRenderer::~CTextureRenderer(){
   if(sound_renderer)
      sound_renderer->Release();
}
