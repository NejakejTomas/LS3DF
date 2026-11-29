#define LAYOUT_PAD_ISHOW
#include "LayoutPad.h"
#include <windows.h>
#include <math.h>
#include "IGraph\IShow.h"
#include <streams.h>          //after IShow.h: LS3DF has CBaseVideoRenderer's inline copies after IShow's
#include "IGraph\ITexture.h"
#include "ISnd\IS_driver.h"

                              //rw_data.dll (LS3D: _dtaOpen@8, _dtaRead@12, _dtaSeek@12, _dtaClose@4)
extern "C" int __stdcall dtaOpen(const char *name, int mode);
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
extern "C" int __stdcall dtaSeek(int handle, int pos, int mode);
extern "C" bool __stdcall dtaClose(int handle);

extern unsigned int ZBufferEnable; //I3d_driver.cpp; D3DZB_... used when the z-buffer is on

//----------------------------
                              //vorbisfile.dll (Ogg Vorbis 1.0, names from vorbisfile.h); only what IShow uses.
                              // The functions and callbacks are __cdecl (the project's default is __fastcall)
struct OggVorbis_File{
   char unknown[0x2d0];       //not used here
};

struct vorbis_info{
   int version;
   int channels;
   long rate;
};

struct ov_callbacks{
   size_t (__cdecl *read_func)(void *ptr, size_t size, size_t nmemb, void *datasource);
   int (__cdecl *seek_func)(void *datasource, __int64 offset, int whence);
   int (__cdecl *close_func)(void *datasource);
   long (__cdecl *tell_func)(void *datasource);
};

extern "C"{
int __cdecl ov_open_callbacks(void *datasource, OggVorbis_File *vf, char *initial, long ibytes,
   ov_callbacks callbacks);
int __cdecl ov_clear(OggVorbis_File *vf);
vorbis_info *__cdecl ov_info(OggVorbis_File *vf, int link);
long __cdecl ov_read(OggVorbis_File *vf, char *buffer, int length, int bigendianp, int word, int sgned,
   int *bitstream);
int __cdecl ov_time_seek(OggVorbis_File *vf, double pos);
double __cdecl ov_time_tell(OggVorbis_File *vf);
}

//----------------------------
                              //binkw32.dll (Bink SDK names); only what IShow uses
                              //LS3DF's Rich header and import order: binkw32.lib came as a default library
                              // from an object, after LIBCMT and OLDNAMES (docs/toolchain.md)
#pragma comment(lib, "binkw32.lib")
typedef void *(__stdcall *BINKSNDSYSOPEN)(unsigned long param);

extern "C"{
__declspec(dllimport) BINK *__stdcall BinkOpen(const char *name, unsigned int flags);
__declspec(dllimport) void __stdcall BinkClose(BINK *bink);
__declspec(dllimport) int __stdcall BinkWait(BINK *bink);
__declspec(dllimport) int __stdcall BinkDoFrame(BINK *bink);
__declspec(dllimport) void __stdcall BinkNextFrame(BINK *bink);
__declspec(dllimport) int __stdcall BinkCopyToBufferRect(BINK *bink, void *dest, int dest_pitch,
   unsigned int dest_height, unsigned int dest_x, unsigned int dest_y, unsigned int src_x, unsigned int src_y,
   unsigned int src_w, unsigned int src_h, unsigned int flags);
__declspec(dllimport) int __stdcall BinkPause(BINK *bink, int pause);
__declspec(dllimport) void __stdcall BinkGoto(BINK *bink, unsigned int frame, int flags);
__declspec(dllimport) void __stdcall BinkSetVolume(BINK *bink, unsigned int track_id, int volume);
__declspec(dllimport) int __stdcall BinkSetSoundSystem(BINKSNDSYSOPEN open, unsigned long param);
__declspec(dllimport) void *__stdcall BinkOpenDirectSound(unsigned long param);
}

#define BINKSURFACE32         3
#define BINKSURFACE555        9
#define BINKSURFACE565        10
#define BINKCOPYALL           0x80000000

//----------------------------
                              //.ogg sound buffer: SOUND_NUM_BLOCKS blocks; the sound thread refills the played
                              // part when the play cursor passes the end of a block (names are guesses)
#define SOUND_BLOCK_SIZE      0xc000
#define SOUND_NUM_BLOCKS      11
#define OGG_READ_SIZE         0x1000      //bytes decoded by one ov_read

//----------------------------
                              //CLSID of the renderer (the value of the DirectX SDK sample Texture3D)
struct __declspec(uuid("{71771540-2017-11cf-ae26-0020afd79767}")) CLSID_TextureRenderer;

//----------------------------
                              //DirectShow renderer that gives the video frames to IShow (based on the DirectX SDK
                              // sample Texture3D)
class CTextureRenderer: public CBaseVideoRenderer{
public:
                              //+0x160, video size (members of the SDK sample: m_lVidWidth, ...); unsigned
                              // here (m_PrepareVerts converts them to float as unsigned)
   unsigned int vid_width;
   unsigned int vid_height;
   LONG vid_pitch;
   IBaseFilter *sound_renderer;  //+0x16c, made by IShow::m_CreateCTextureRenderer for the audio stream
   IShow *show;               //+0x170, owner
   D3DFORMAT texture_format;  //+0x174, format of the region textures (SetMediaType)

   CTextureRenderer(LPUNKNOWN unk, HRESULT *hr):
      CBaseVideoRenderer(__uuidof(CLSID_TextureRenderer), NAME("Texture Renderer"), unk, hr)
   {
      *hr = S_OK;
      texture_format = D3DFMT_UNKNOWN;
      sound_renderer = NULL;
   }
// LS3DF 0x100753e0 CTextureRenderer::`scalar deleting destructor'
   ~CTextureRenderer();

   HRESULT CheckMediaType(const CMediaType *media_type);
   HRESULT SetMediaType(const CMediaType *media_type);
   HRESULT DoRenderSample(IMediaSample *sample);
};
                              //CBaseVideoRenderer's IUnknown methods come from DECLARE_IUNKNOWN in the SDK's
                              // renbase.h; VC6 emits them (and their adjustor thunks) with the vtable of
                              // CTextureRenderer
// LS3DF 0x10075770 CBaseVideoRenderer::QueryInterface`adjustor{4}'
// LS3DF 0x10075780 CBaseVideoRenderer::AddRef`adjustor{4}'
// LS3DF 0x10075790 CBaseVideoRenderer::Release`adjustor{4}'
// LS3DF 0x100757a0 CBaseVideoRenderer::QueryInterface`adjustor{212}'
// LS3DF 0x100757b0 CBaseVideoRenderer::AddRef`adjustor{212}'
// LS3DF 0x100757c0 CBaseVideoRenderer::Release`adjustor{212}'
// LS3DF 0x100757d0 CBaseVideoRenderer::QueryInterface`adjustor{216}'
// LS3DF 0x100757e0 CBaseVideoRenderer::AddRef`adjustor{216}'
// LS3DF 0x100757f0 CBaseVideoRenderer::Release`adjustor{216}'
// LS3DF 0x10075860 CBaseVideoRenderer::QueryInterface
// LS3DF 0x10075870 CBaseVideoRenderer::AddRef
// LS3DF 0x10075880 CBaseVideoRenderer::Release

//----------------------------
                              //m_CreateCTextureRenderer: the AVI splitter filter and its pins (LS3D names)
char szName[256];             //name of a filter of the graph
AM_MEDIA_TYPE *pMedTypes[20];
ULONG MedTypeCnt;
ULONG PinCnt;
IPin *pPinArray[20];
                              //explicitly initialized: LS3DF has them after the other globals, in this order
IBaseFilter *pAVISplitter = NULL;   //bug of the original: released, but never set back to NULL
IEnumMediaTypes *pEnumMTypes = NULL;
IEnumPins *pEnumPins = NULL;

//----------------------------

// LS3DF 0x100733a0
IShow::IShow():
   regions(1)
{
   init = false;
   ref = 1;
   graph_builder = NULL;
   media_control = NULL;
   media_seeking = NULL;
   basic_audio = NULL;
   media_event = NULL;
   bink = NULL;
   ac3_stream = -1;
   ac3_device_open = false;
   ac3_paused = false;
   ac3_finished = false;
   sound_thread_id = 0;
   sound_thread = NULL;
   sound_event = NULL;
   num_blocks_played = 0;
   write_pos = 0;
   filling = false;
   sound_buffer = NULL;
   sound_notify = NULL;
   sound_buffer_size = 0;
   ogg_file = NULL;
   ogg_handle = -1;
   memset(&rect, 0, sizeof(rect));
   volume = 1.0f;
   flags = 0;
   texture_renderer = NULL;
                              //the render window
   HWND hwnd = (m_InitDesc.flags&IGINIT_CHILD_WINDOW) ? m_ChildHWnd : m_MainHWnd;
   RECT rc = {0, 0, 640, 480};
   GetClientRect(hwnd, &rc);
   rect = rc;
   m_PrepareVerts();
   decoded_frame_num = 0;
}

//----------------------------

// LS3DF 0x100734c0
IShow::~IShow(){
   Close();
   AC3Close();
   if(media_seeking)
      media_seeking->Release();
   if(media_control)
      media_control->Release();
   if(media_event)
      media_event->Release();
   if(basic_audio)
      basic_audio->Release();
   if(graph_builder)
      graph_builder->Release();
}

//----------------------------

// LS3DF 0x10073570
int IShow::AddRef(){
   return ++ref;
}

//----------------------------

                              //bug of the original: closes the show also when references remain
// LS3DF 0x10073580
int IShow::Release(){
   Close();
   if(--ref < 0){
      dbgPrintf("!! m_RefCount  IShow this:0x%x", this);
      return 0;
   }
   if(ref)
      return ref;
   delete this;
   return 0;
}

//----------------------------

inline void IShow::m_DecodeOgg(char *&dst, int size, int *bitstream){
   while(size > 0){
      long num = ov_read(ogg_file, dst, (size < OGG_READ_SIZE) ? size : OGG_READ_SIZE, 0, 2, 1, bitstream);
      dst += num;
      size -= num;
      if(num <= 0){
         memset(dst, 0, size);
         flags |= SHOWF_SOUND_END;
         break;
      }
   }
}

//----------------------------

// LS3DF 0x100735d0
void IShow::m_FillSoundBuffer(bool all){
                              //the sound thread and the caller may fill at the same time
   while(filling)
      Sleep(0);
   filling = true;
   char *dst;
   DWORD size;
   int play_pos;              //signed, as write_pos (LS3DF compares them as int)
   int bitstream;
   if(all){
      if(SUCCEEDED(sound_buffer->Lock(0, 0, (void**)&dst, &size, NULL, NULL, DSBLOCK_ENTIREBUFFER))){
         char *start = dst;
         m_DecodeOgg(dst, size, &bitstream);
         sound_buffer->Unlock(start, size, NULL, 0);
         write_pos = 0;
      }
   }else{
      if(SUCCEEDED(sound_buffer->GetCurrentPosition((DWORD*)&play_pos, NULL))){
         bool ok = true;
         if(play_pos < write_pos){
                              //the play cursor wrapped: first fill up to the end of the buffer
            if(FAILED(sound_buffer->Lock(write_pos, sound_buffer_size - write_pos, (void**)&dst, &size, NULL,
               NULL, 0)))
               ok = false;
            else{
               write_pos = 0;
               char *start = dst;
               if(flags&SHOWF_SOUND_END)
                  memset(dst, 0, size);
               else
                  m_DecodeOgg(dst, size, &bitstream);
               sound_buffer->Unlock(start, size, NULL, 0);
            }
         }
         if(ok && play_pos > write_pos){
            if(SUCCEEDED(sound_buffer->Lock(write_pos, play_pos - write_pos, (void**)&dst, &size, NULL, NULL,
               0))){
               write_pos = play_pos;
               char *start = dst;
               if(flags&SHOWF_SOUND_END)
                  memset(dst, 0, size);
               else
                  m_DecodeOgg(dst, size, &bitstream);
               sound_buffer->Unlock(start, size, NULL, 0);
            }
         }
      }
   }
   filling = false;
}

//----------------------------
                              //Bink: copy the decoded frame into the region textures
// LS3DF 0x100738a0
void __cdecl CopyFrameToAllTextures(IShow *show){
   for(int i = show->regions.size(); i--; ){
      REGION_STRUCT &reg = show->regions[i];
      unsigned int pitch;
      void *dst = reg.texture->Lock(NULL, pitch, 0);
      unsigned int surface_type = 0;
      switch(reg.texture->format){
      case D3DFMT_A8R8G8B8:
      case D3DFMT_X8R8G8B8:
         surface_type = BINKSURFACE32;
         break;
      case D3DFMT_X1R5G5B5:
      case D3DFMT_A1R5G5B5:
         surface_type = BINKSURFACE555;
         break;
      case D3DFMT_R5G6B5:
         surface_type = BINKSURFACE565;
         break;
      default:
         dbgPrintf("CopyFrameToAllTextures() - ERROR! Unsupported destination texture format: %s !",
            pGlobalIGraph->GetFormatName(reg.texture->format));
      }
      BinkCopyToBufferRect(show->bink, dst, pitch, reg.size_y, 0, 0, reg.x, reg.y, reg.size_x, reg.size_y,
         surface_type | BINKCOPYALL);
      reg.texture->Unlock();
      reg.texture->UpdateToVRAM(NULL);
   }
}

//----------------------------
                              //split a size_x * size_y video frame into regions of the maximal texture size and
                              // make their textures (cleared to black); returns the format of the first texture
// LS3DF 0x100739b0
D3DFORMAT __cdecl CreateRegions(int size_x, int size_y, IShow *show){
   int y = 0;
   for(int rest_y = size_y; rest_y > 0; ){
      int region_sy = (rest_y > (int)m_MaxTextureHeight) ? m_MaxTextureHeight : rest_y;
      rest_y -= region_sy;
      int x = 0;
      for(int rest_x = size_x; rest_x > 0; ){
         int region_sx = (rest_x > (int)m_MaxTextureWidth) ? m_MaxTextureWidth : rest_x;
         rest_x -= region_sx;
         REGION_STRUCT reg;
         reg.x = x;
         reg.y = y;
         reg.size_x = region_sx;
         reg.size_y = region_sy;
         reg.texture = pGlobalIGraph->CreateITexture();
         reg.texture->Create(NULL, NULL, (show->flags&ITC_TRUECOLOR) | ITC_EMPTY, region_sx, region_sy, 0);
         switch(reg.texture->format){
         case D3DFMT_A8R8G8B8:
         case D3DFMT_X8R8G8B8:
            reg.texture->Fill(NULL, 0xff000000, 0);
            break;
         case D3DFMT_X1R5G5B5:
         case D3DFMT_A1R5G5B5:
            reg.texture->Fill(NULL, 0x8000, 0);
            break;
         case D3DFMT_R5G6B5:
            reg.texture->Fill(NULL, 0, 0);
            break;
         }
         show->regions.push_back(reg);
         x += region_sx;
      }
      y += region_sy;
   }
   return show->regions[0].texture->format;
}

//----------------------------

DWORD WINAPI SoundThreadProc(void *param);
static size_t __cdecl OggRead(void *ptr, size_t size, size_t nmemb, void *datasource);
static int __cdecl OggSeek(void *datasource, __int64 offset, int whence);
static int __cdecl OggClose(void *datasource);
static long __cdecl OggTell(void *datasource);

//----------------------------

// LS3DF 0x10073ba0
LS3D_RESULT IShow::Open(const char *name, unsigned int open_flags){
   Close();
   flags = open_flags;
   if(strstr(name, ".ogg") || strstr(name, ".OGG")){
                              //sound only: streamed into a DirectSound buffer by SoundThreadProc
      if(!pISndDriver->IsInit())
         return I3DERR_NOTINITIALIZED;
      ogg_handle = dtaOpen(name, 0);
      if(ogg_handle < 0)
         return I3DERR_NOFILE;
      ogg_file = new OggVorbis_File;
      ov_callbacks callbacks = {OggRead, OggSeek, OggClose, OggTell};
      if(ov_open_callbacks(&ogg_handle, ogg_file, NULL, 0, callbacks) < 0)
         return I3DERR_FILECORRUPTED;
      vorbis_info *vi = ov_info(ogg_file, -1);

      PCMWAVEFORMAT pcmwf;
      memset(&pcmwf, 0, sizeof(pcmwf));
      pcmwf.wf.wFormatTag = WAVE_FORMAT_PCM;
      pcmwf.wf.nChannels = vi->channels;
      pcmwf.wBitsPerSample = 16;
      pcmwf.wf.nSamplesPerSec = vi->rate;
      pcmwf.wf.nBlockAlign = pcmwf.wf.nChannels * pcmwf.wBitsPerSample / 8;
      pcmwf.wf.nAvgBytesPerSec = pcmwf.wf.nSamplesPerSec * pcmwf.wf.nBlockAlign;

      DSBUFFERDESC desc;
      memset(&desc, 0, sizeof(desc));
      desc.dwSize = sizeof(desc);
      desc.dwFlags = DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLVOLUME;
      desc.dwBufferBytes = sound_buffer_size = SOUND_NUM_BLOCKS * SOUND_BLOCK_SIZE;
      desc.lpwfxFormat = (WAVEFORMATEX*)&pcmwf;
      IDirectSoundBuffer *dsb;
      if(FAILED(pISndDriver->lpDS8->CreateSoundBuffer(&desc, &dsb, NULL)))
         return I3DERR_GENERIC;
      if(FAILED(dsb->QueryInterface(IID_IDirectSoundBuffer8, (void**)&sound_buffer)))
         return I3DERR_GENERIC;
      dsb->Release();
      if(FAILED(sound_buffer->QueryInterface(IID_IDirectSoundNotify, (void**)&sound_notify)))
         return I3DERR_GENERIC;
                              //an event at the end of each block
      sound_event = CreateEvent(NULL, FALSE, FALSE, NULL);
      DSBPOSITIONNOTIFY notify[SOUND_NUM_BLOCKS];
      for(unsigned int i = 0; i < SOUND_NUM_BLOCKS; i++){
         notify[i].dwOffset = (i + 1) * SOUND_BLOCK_SIZE - 1;
         notify[i].hEventNotify = sound_event;
      }
      if(FAILED(sound_notify->SetNotificationPositions(SOUND_NUM_BLOCKS, notify)))
         return I3DERR_GENERIC;
      m_FillSoundBuffer(true);
      flags |= SHOWF_SOUND_FILLED;
      sound_buffer->SetCurrentPosition(0);
      num_blocks_played = 0;
      write_pos = 0;
      sound_thread = CreateThread(NULL, 0, SoundThreadProc, this, 0, &sound_thread_id);
      flags |= SHOWF_OGG;
   }else
   if(strstr(name, ".bik") || strstr(name, ".BIK")){
      if(pISndDriver->IsInit())
         BinkSetSoundSystem(BinkOpenDirectSound, (unsigned long)pISndDriver->lpDS8);
      bink = BinkOpen(name, 0);
      if(!bink){
         dbgPrintf("ERROR! IShow::Open() - %s", name);
         return I3DERR_NOFILE;
      }
      CreateRegions(bink->Width, bink->Height, this);
   }else{
      if(!graph_builder){
         CoCreateInstance(CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER, IID_IGraphBuilder, (void**)&graph_builder);
         if(!graph_builder)
            return I3DERR_GENERIC;
         graph_builder->QueryInterface(IID_IMediaSeeking, (void**)&media_seeking);
         graph_builder->QueryInterface(IID_IMediaControl, (void**)&media_control);
         graph_builder->QueryInterface(IID_IMediaEvent, (void**)&media_event);
         graph_builder->QueryInterface(IID_IBasicAudio, (void**)&basic_audio);
      }
      WCHAR wname[250];
      MultiByteToWideChar(CP_ACP, 0, name, -1, wname, 250);
      HRESULT hr;
      if(strstr(name, ".avi") || strstr(name, ".AVI"))
         hr = m_CreateCTextureRenderer(wname);
      else
         hr = graph_builder->RenderFile(wname, NULL);
      if(FAILED(hr)){
         dbgPrintf("ERROR! IShow::Open() - %s", name);
         return I3DERR_NOFILE;
      }
   }
   init = true;
   SetRect(NULL);
   SetVolume(volume);
   return I3D_OK;
}

//----------------------------
                              //.ogg: refill the played blocks of the sound buffer; stop at the end of the stream
// LS3DF 0x10073fe0
DWORD WINAPI SoundThreadProc(void *param){
   IShow *show = (IShow*)param;
   while(true){
      Sleep(0);
      if(MsgWaitForMultipleObjects(1, &show->sound_event, FALSE, INFINITE, QS_ALLEVENTS) != WAIT_OBJECT_0)
         continue;
      if(show->num_blocks_played >= SOUND_NUM_BLOCKS){
         if(show->flags&SHOWF_SOUND_END){
            show->sound_buffer->Stop();
            show->sound_buffer->SetCurrentPosition(0);
            show->flags &= ~(SHOWF_SOUND_FILLED | SHOWF_PLAYING | SHOWF_SOUND_END);
         }
         show->num_blocks_played = 0;
      }
      if(show->flags&SHOWF_PLAYING){
         show->m_FillSoundBuffer(false);
         show->num_blocks_played++;
      }
   }
}

//----------------------------
                              //callbacks of ov_open_callbacks; 'datasource' points to the rw_data file handle
// LS3DF 0x10074060
static size_t __cdecl OggRead(void *ptr, size_t size, size_t nmemb, void *datasource){
   return dtaRead(*(int*)datasource, ptr, size * nmemb);
}

// LS3DF 0x10074080
static int __cdecl OggSeek(void *datasource, __int64 offset, int whence){
   return (dtaSeek(*(int*)datasource, (int)offset, whence) != -1) ? 0 : -1;
}

// LS3DF 0x100740b0
static int __cdecl OggClose(void *datasource){
   return dtaClose(*(int*)datasource);
}

// LS3DF 0x100740c0
static long __cdecl OggTell(void *datasource){
   return dtaSeek(*(int*)datasource, 0, SEEK_CUR);
}

//----------------------------

// LS3DF 0x100740e0
bool IShow::IsInit(){
   return init;
}

//----------------------------

                              //bug of the original: the sound thread handle, sound_buffer and sound_notify are
                              // not released
// LS3DF 0x100740f0
void IShow::Close(){
   Stop();
   for(int i = regions.size(); i--; )
      regions[i].texture->Release();
   regions.clear();
   if(bink){
      BinkClose(bink);
      bink = NULL;
   }
   if(sound_event){
      TerminateThread(sound_thread, 0);
      sound_thread = NULL;
      sound_thread_id = 0;
      CloseHandle(sound_event);
      sound_event = NULL;
   }
   if(ogg_handle >= 0){
      ov_clear(ogg_file);
      ogg_handle = -1;
   }
   if(ogg_file){
      delete ogg_file;
      ogg_file = NULL;
   }
   decoded_frame_num = 0;
   init = false;
}

//----------------------------

// LS3DF 0x100741c0
LS3D_RESULT IShow::Play(){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   if(bink){
      if(flags&SHOWF_PAUSED){
         BinkPause(bink, 0);
         flags &= ~SHOWF_PAUSED;
      }
      flags |= SHOWF_PLAYING;
      return I3D_OK;
   }
   if(flags&SHOWF_OGG){
      if(!(flags&SHOWF_PLAYING)){
         if(!(flags&SHOWF_SOUND_FILLED)){
            if(!(flags&SHOWF_PAUSED))
               SetCurrentPos(0);
            m_FillSoundBuffer(true);
            flags |= SHOWF_SOUND_FILLED;
         }
         sound_buffer->Play(0, 0, DSBPLAY_LOOPING);
         flags = (flags & ~(SHOWF_PAUSED | SHOWF_SOUND_END)) | SHOWF_PLAYING;
      }
      return I3D_OK;
   }
   if(media_control)
      media_control->Run();
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074270
LS3D_RESULT IShow::Stop(){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   if(bink){
      flags &= ~(SHOWF_PLAYING | SHOWF_PAUSED);
      SetCurrentPos(0);
      return I3D_OK;
   }
   if(flags&SHOWF_OGG){
      sound_buffer->Stop();
      sound_buffer->SetCurrentPosition(0);
      flags &= ~(SHOWF_SOUND_FILLED | SHOWF_PAUSED | SHOWF_PLAYING | SHOWF_SOUND_END);
      num_blocks_played = 0;
      write_pos = 0;
      return I3D_OK;
   }
   media_control->Stop();
   SetCurrentPos(0);
   decoded_frame_num = 0;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074300
LS3D_RESULT IShow::Pause(){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   if(bink){
      if(flags&SHOWF_PLAYING){
         BinkPause(bink, 1);
         flags = (flags & ~SHOWF_PLAYING) | SHOWF_PAUSED;
      }
      return I3D_OK;
   }
   if(flags&SHOWF_OGG){
      if(flags&SHOWF_PLAYING){
         Stop();
         flags |= SHOWF_PAUSED;
      }
      return I3D_OK;
   }
   media_control->Pause();
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074380
void IShow::m_PrepareVerts(){
   float scale_x, scale_y;
   if(bink){
      scale_x = (float)rect.right / (float)bink->Width;
      scale_y = (float)rect.bottom / (float)bink->Height;
   }else{
      if(!texture_renderer)
         return;
      scale_x = (float)rect.right / (float)texture_renderer->vid_width;
      scale_y = (float)rect.bottom / (float)texture_renderer->vid_height;
   }
                              //the vertices are in triangle strip order: left top, right top, left bottom,
                              // right bottom
   for(int i = regions.size(); i--; ){
      regions[i].verts[0].diffuse = 0xffffffff;
      regions[i].verts[0].x = (float)regions[i].x * scale_x + (float)rect.left;
      regions[i].verts[0].y = (float)regions[i].y * scale_y + (float)rect.top;
      regions[i].verts[0].z = 0.0f;
      regions[i].verts[0].rhw = 1.0f;
      regions[i].verts[0].u = 0.0f;
      regions[i].verts[0].v = 0.0f;

      regions[i].verts[1].diffuse = 0xffffffff;
      regions[i].verts[1].x = (float)(regions[i].x + regions[i].size_x) * scale_x + (float)rect.left;
      regions[i].verts[1].y = regions[i].verts[0].y;
      regions[i].verts[1].z = 0.0f;
      regions[i].verts[1].rhw = 1.0f;
      regions[i].verts[1].u = (float)regions[i].size_x / (float)regions[i].texture->size_x;
      regions[i].verts[1].v = 0.0f;

      regions[i].verts[2].diffuse = 0xffffffff;
      regions[i].verts[2].x = regions[i].verts[0].x;
      regions[i].verts[2].y = (float)(regions[i].y + regions[i].size_y) * scale_y + (float)rect.top;
      regions[i].verts[2].z = 0.0f;
      regions[i].verts[2].rhw = 1.0f;
      regions[i].verts[2].u = 0.0f;
      regions[i].verts[2].v = (float)regions[i].size_y / (float)regions[i].texture->size_y;

      regions[i].verts[3].diffuse = 0xffffffff;
      regions[i].verts[3].x = regions[i].verts[1].x;
      regions[i].verts[3].y = regions[i].verts[2].y;
      regions[i].verts[3].z = 0.0f;
      regions[i].verts[3].rhw = 1.0f;
      regions[i].verts[3].u = regions[i].verts[1].u;
      regions[i].verts[3].v = regions[i].verts[2].v;
   }
}

//----------------------------

                              //rc = NULL: the client area of the render window
// LS3DF 0x100745a0
LS3D_RESULT IShow::SetRect(RECT *rc){
   HWND hwnd = (m_InitDesc.flags&IGINIT_CHILD_WINDOW) ? m_ChildHWnd : m_MainHWnd;
   RECT r = {0, 0, 640, 480};
   if(!rc)
      GetClientRect(hwnd, &r);
   else
      r = *rc;
   rect = r;
   m_PrepareVerts();
   return I3D_OK;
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

// LS3DF 0x10074680
LS3D_RESULT IShow::GetVideoRect(RECT *rc){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   rc->left = 0;
   rc->top = 0;
   rc->right = 0;
   rc->bottom = 0;
   if(bink){
      rc->right = bink->Width;
      rc->bottom = bink->Height;
      return I3D_OK;
   }
   if(!texture_renderer)
      return I3DERR_NOTINITIALIZED;
   rc->right = texture_renderer->vid_width;
   rc->bottom = texture_renderer->vid_height;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074700
unsigned int IShow::GetEvent(){
   if(!init)
      return (unsigned int)-1;
   if(bink){
      if(flags&SHOWF_PLAYING)
         return SHOW_EVENT_PLAYING;
      return (flags&SHOWF_PAUSED) ? SHOW_EVENT_PAUSED : SHOW_EVENT_END;
   }
   if(flags&SHOWF_OGG){
      if(flags&SHOWF_PLAYING)
         return SHOW_EVENT_PLAYING;
      return (flags&SHOWF_PAUSED) ? SHOW_EVENT_PAUSED : SHOW_EVENT_END;
   }
   long code, param1, param2;
   while(media_event->GetEvent(&code, &param1, &param2, 0) >= 0){
      media_event->FreeEventParams(code, param1, param2);
      switch(code){
      case EC_COMPLETE:
      case EC_USERABORT:
         Stop();
         return SHOW_EVENT_END;
      case EC_PAUSED:
         return SHOW_EVENT_PAUSED;
      }
   }
   return SHOW_EVENT_PLAYING;
}

//----------------------------

                              //pos in milliseconds
// LS3DF 0x10074800
LS3D_RESULT IShow::SetCurrentPos(unsigned int pos){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   if(bink){
      BinkGoto(bink, (unsigned int)((float)(bink->unknown_2c0 * pos) / ((float)bink->unknown_2bc * .001f)), 0);
      return I3D_OK;
   }
   if(flags&SHOWF_OGG){
      if(flags&SHOWF_PLAYING)
         sound_buffer->Stop();
      if(!ov_time_seek(ogg_file, (float)pos * .001f)){
         flags &= ~SHOWF_SOUND_END;
         m_FillSoundBuffer(true);
         flags |= SHOWF_SOUND_FILLED;
         sound_buffer->SetCurrentPosition(0);
         if(flags&SHOWF_PLAYING)
            sound_buffer->Play(0, 0, DSBPLAY_LOOPING);
         else
            flags |= SHOWF_PAUSED;
         return I3D_OK;
      }
      return I3DERR_GENERIC;
   }
                              //bug of the original: pos * 10000 is computed in 32 bits (wraps after 7 minutes)
   REFERENCE_TIME time = pos * 10000;
   media_seeking->SetPositions(&time, AM_SEEKING_AbsolutePositioning, NULL, AM_SEEKING_NoPositioning);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074960
LS3D_RESULT IShow::GetCurrentPos(unsigned int *pos){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   if(bink){
      *pos = (unsigned int)((float)(bink->unknown_2bc * bink->FrameNum) * .001f / bink->unknown_2c0);
      return I3D_OK;
   }
   if(flags&SHOWF_OGG){
      *pos = (unsigned int)(ov_time_tell(ogg_file) * 1000.0);
      return I3D_OK;
   }
   REFERENCE_TIME time;
   media_seeking->GetCurrentPosition(&time);
   *pos = (unsigned int)(time / 10000);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074a30
LS3D_RESULT IShow::SetVolume(float vol){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   if(!pISndDriver->IsInit())
      vol = 0.0f;
   volume = vol;
   if(bink){
      BinkSetVolume(bink, 0, (int)(vol * 32768.0f));
      return I3D_OK;
   }
                              //DirectSound volume in 1/100 dB
   int db;
   if(vol < MRG_ZERO)
      db = DSBVOLUME_MIN;
   else{
      db = (int)(log(vol) * 866.0);
      if(db < DSBVOLUME_MIN)
         db = DSBVOLUME_MIN;
   }
   if(flags&SHOWF_OGG)
      sound_buffer->SetVolume(db);
   else
      basic_audio->put_Volume(db);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074ae0
int IShow::GetRegionCnt(){
   return regions.size();
}

//----------------------------

// LS3DF 0x10074af0
REGION_STRUCT *IShow::GetRegions(){
   Sleep(0);
   return regions.begin();
}

//----------------------------

inline void IShow::m_UpdateBinkFrame(){
   if(bink && !BinkWait(bink)){
      BinkDoFrame(bink);
      CopyFrameToAllTextures(this);
      if(bink->FrameNum == bink->Frames)
         Stop();
      else
         BinkNextFrame(bink);
   }
}

//----------------------------

// LS3DF 0x10074b10
LS3D_RESULT IShow::UpdateFrame(){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   m_UpdateBinkFrame();
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074b70
LS3D_RESULT IShow::RenderCurrentFrame(){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   m_UpdateBinkFrame();
   setNewAlphaOp(D3DTOP_MODULATE);
   setNewColorOp(D3DTOP_MODULATE);
   if(m_CurrColorOp1 != D3DTOP_DISABLE){
      m_CurrColorOp1 = D3DTOP_DISABLE;
      m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
   }
   setNewAlphaState(ALPHASTATE_OFF);
   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   setNewClipState(CLIPSTATE_ON);
   m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
   for(int i = regions.size(); i--; ){
      pGlobalIGraph->SetTexture(regions[i].texture);
      pGlobalIGraph->DrawPrimitiveList(PT_TRIANGLESTRIP, 2, regions[i].verts, ST_TLVERTEX);
   }
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, ZBufferEnable);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074d70
LS3D_RESULT IShow::RenderVideoUntilKeyPressOrEnd(){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   Play();
   setNewAlphaOp(D3DTOP_MODULATE);
   setNewColorOp(D3DTOP_MODULATE);
   if(m_CurrColorOp1 != D3DTOP_DISABLE){
      m_CurrColorOp1 = D3DTOP_DISABLE;
      m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
   }
   setNewAlphaState(ALPHASTATE_OFF);
   setNewFogState(FOGSTATE_OFF, FOGTYPE_LINEAR, 0.0f, 0.0f, 0);
   int last_frame = decoded_frame_num - 1;
   while(GetEvent() != SHOW_EVENT_END){
      pGlobalIGraph->ProcessWinMessages();
      pGlobalIGraph->UpdateKeyboardData();
      if(pGlobalIGraph->ReadKey()){
         Stop();
         break;
      }
      if(bink){
         pGlobalIGraph->Clear(0, 1.0f, 3);
         pGlobalIGraph->BeginScene();
         RenderCurrentFrame();
         pGlobalIGraph->EndScene();
         pGlobalIGraph->Present();
      }else
      if(last_frame != decoded_frame_num){
                              //a new frame from the texture renderer
         last_frame = decoded_frame_num;
         pGlobalIGraph->Clear(0, 1.0f, 3);
         pGlobalIGraph->BeginScene();
         RenderCurrentFrame();
         pGlobalIGraph->EndScene();
         pGlobalIGraph->Present();
      }else
         Sleep(0);
   }
   return I3D_OK;
}

//----------------------------

                              //find the "AVI Splitter" filter of the graph and keep it in pAVISplitter (name ours;
                              // inlined, a separate function gives LS3DF's scheduling of enum_filters = NULL;
                              // not static: compiled before m_CreateCTextureRenderer, as LS3DF's string order
                              // shows, then dropped by the linker)
void FindAVISplitter(IGraphBuilder *graph){
   IBaseFilter *filter;
   ULONG num_fetched;
   IEnumFilters *enum_filters = NULL;
   graph->EnumFilters(&enum_filters);
   while(enum_filters->Next(1, &filter, &num_fetched) == S_OK){
      FILTER_INFO info;
      filter->QueryFilterInfo(&info);
      WideCharToMultiByte(CP_ACP, 0, info.achName, -1, szName, sizeof(szName), NULL, NULL);
      if(!strcmp(szName, "AVI Splitter")){
         pAVISplitter = filter;
         filter->AddRef();
      }
      info.pGraph->Release();
      filter->Release();
   }
   enum_filters->Release();
}

//----------------------------

// LS3DF 0x10074f40
long IShow::m_CreateCTextureRenderer(unsigned short *file_name){
   HRESULT hr = -1;
   IPin *renderer_in_pin = NULL;
   IBaseFilter *source_filter = NULL;
   IPin *source_out_pin = NULL;
   texture_renderer = new CTextureRenderer(NULL, &hr);
   if(FAILED(hr)){
      dbgPrintf("IShow::m_CreateCTextureRenderer() - ERROR! Could not create texture renderer object!  hr=0x%x",
         hr);
      return E_FAIL;
   }
   texture_renderer->show = this;
   IBaseFilter *renderer = texture_renderer;
   hr = graph_builder->AddFilter(renderer, L"TEXTURERENDERER");
   if(FAILED(hr)){
      dbgPrintf("IShow::m_CreateCTextureRenderer() - ERROR! Could not add renderer filter to graph!  hr=0x%x", hr);
      return hr;
   }
   hr = graph_builder->AddSourceFilter(file_name, L"SOURCE", &source_filter);
   if(FAILED(hr)){
      dbgPrintf("IShow::m_CreateCTextureRenderer() - ERROR! Could not create source filter to graph!  hr=0x%x",
         hr);
      return hr;
   }
   hr = renderer->FindPin(L"In", &renderer_in_pin);
   if(FAILED(hr)){
      dbgPrintf("IShow::m_CreateCTextureRenderer() - ERROR! Could not find input pin!  hr=0x%x", hr);
      return hr;
   }
   hr = source_filter->FindPin(L"Output", &source_out_pin);
   if(FAILED(hr)){
      dbgPrintf("IShow::m_CreateCTextureRenderer() - ERROR! Could not find output pin!  hr=0x%x", hr);
      return hr;
   }
   hr = graph_builder->Connect(source_out_pin, renderer_in_pin);
   if(FAILED(hr)){
      dbgPrintf("IShow::m_CreateCTextureRenderer() - ERROR! Could not connect pins!  hr=0x%x", hr);
      return hr;
   }
   renderer_in_pin->Release();
   source_out_pin->Release();
   source_filter->Release();

   FindAVISplitter(graph_builder);

   if(pAVISplitter){
                              //connect its first audio pin to a DirectSound renderer
      pAVISplitter->EnumPins(&pEnumPins);
      pEnumPins->Next(20, pPinArray, &PinCnt);
      IPin *audio_pin = NULL;
      for(int i = 0; i < (int)PinCnt; i++){
         pPinArray[i]->EnumMediaTypes(&pEnumMTypes);
         pEnumMTypes->Next(20, pMedTypes, &MedTypeCnt);
         for(int j = 0; j < (int)MedTypeCnt; j++){
            if(!audio_pin && pMedTypes[j]->majortype == MEDIATYPE_Audio){
               audio_pin = pPinArray[i];
               audio_pin->AddRef();
            }
            DeleteMediaType(pMedTypes[j]);
         }
         pEnumMTypes->Release();
         pPinArray[i]->Release();
      }
      pEnumPins->Release();
      if(audio_pin){
         CoCreateInstance(CLSID_DSoundRender, NULL, CLSCTX_INPROC_SERVER, IID_IBaseFilter,
            (void**)&texture_renderer->sound_renderer);
         if(texture_renderer->sound_renderer){
            hr = graph_builder->AddFilter(texture_renderer->sound_renderer, L"SOUNDRENDERER");
            IPin *sound_in_pin;
            hr = texture_renderer->sound_renderer->FindPin(L"Audio Input pin (rendered)", &sound_in_pin);
            if(FAILED(hr)){
               dbgPrintf("IShow::m_CreateCTextureRenderer() - ERROR! Could not find audio input pin!  hr=0x%x",
                  hr);
               return hr;
            }
            hr = graph_builder->Connect(audio_pin, sound_in_pin);
            if(FAILED(hr)){
               dbgPrintf("IShow::m_CreateCTextureRenderer() - ERROR! Could not connect pins!  hr=0x%x", hr);
               return hr;
            }
            sound_in_pin->Release();
            audio_pin->Release();
         }
      }
      pAVISplitter->Release();
   }
   m_PrepareVerts();
   return S_OK;
}

//----------------------------

// LS3DF 0x10075400
CTextureRenderer::~CTextureRenderer(){
   if(sound_renderer)
      sound_renderer->Release();
}

//----------------------------

                              //accept only RGB video in the format of the region textures
// LS3DF 0x10075480
HRESULT CTextureRenderer::CheckMediaType(const CMediaType *media_type){
   HRESULT hr = E_FAIL;
   if(*media_type->FormatType() != FORMAT_VideoInfo)
      return E_INVALIDARG;
   if((show->flags&ITC_TRUECOLOR) && m_TrueColorTexturePixelFormat){
      if(*media_type->Type() == MEDIATYPE_Video && *media_type->Subtype() == MEDIASUBTYPE_RGB32)
         hr = S_OK;
   }else
   if(m_TexturePixelFormat == D3DFMT_R5G6B5){
      if(*media_type->Type() == MEDIATYPE_Video && *media_type->Subtype() == MEDIASUBTYPE_RGB565)
         hr = S_OK;
   }else{
      if(*media_type->Type() == MEDIATYPE_Video && *media_type->Subtype() == MEDIASUBTYPE_RGB555)
         hr = S_OK;
   }
   return hr;
}

//----------------------------

// LS3DF 0x10075530
HRESULT CTextureRenderer::SetMediaType(const CMediaType *media_type){
   VIDEOINFO *info = (VIDEOINFO*)media_type->Format();
   vid_width = info->bmiHeader.biWidth;
   vid_height = abs(info->bmiHeader.biHeight);
                              //bytes per row: 16-bit rows are padded to 4 bytes
   if(info->bmiHeader.biBitCount == 32)
      vid_pitch = vid_width * 4;
   else
                              //odd width (the test is written so to match LS3DF's code)
   if((vid_width - 1) / 2 == vid_width / 2)
      vid_pitch = vid_width * 2 + 2;
   else
      vid_pitch = vid_width * 2;
   texture_format = CreateRegions(vid_width, vid_height, show);
   return texture_format ? S_OK : -1;
}

//----------------------------

                              //copy the frame into the region textures; __asm: the copy loops are hand-written in
                              // LS3DF (rep movsd / rep movsw per row, the video rows are bottom-up)
// LS3DF 0x100755c0
HRESULT CTextureRenderer::DoRenderSample(IMediaSample *sample){
   unsigned int pitch;
   BYTE *src_buffer;
   sample->GetPointer(&src_buffer);
   for(int i = show->regions.size(); i--; ){
      REGION_STRUCT &reg = show->regions[i];
      BYTE *src;
      void *dst = reg.texture->Lock(NULL, pitch, 0);
      switch(texture_format){
      case D3DFMT_A8R8G8B8:
      case D3DFMT_X8R8G8B8:
         {
            src = src_buffer + (vid_height - reg.y - 1) * vid_pitch + reg.x * 4;
            int size_x = reg.size_x;
            int size_y = reg.size_y;
                              //bytes from the end of a row to the start of the next one
            int dst_skip = pitch - size_x * 4;
            int src_skip = size_x * 4 + vid_pitch;
            __asm{
               mov esi, src
               mov edi, dst
               mov edx, size_y
            row_32:
               mov ecx, size_x
               rep movsd
               add edi, dst_skip
               sub esi, src_skip
               dec edx
               jnz row_32
            }
         }
         break;
      case D3DFMT_R5G6B5:
      case D3DFMT_X1R5G5B5:
      case D3DFMT_A1R5G5B5:
         {
            src = src_buffer + (vid_height - reg.y - 1) * vid_pitch + reg.x * 2;
            int size_x = reg.size_x;
            int size_y = reg.size_y;
            int dst_skip = pitch - size_x * 2;
            int src_skip = size_x * 2 + vid_pitch;
            __asm{
               mov esi, src
               mov edi, dst
               mov edx, size_y
            row_16:
               mov ecx, size_x
               rep movsw
               add edi, dst_skip
               sub esi, src_skip
               dec edx
               jnz row_16
            }
         }
         break;
      default:
         dbgPrintf("IShow::DoRenderSample() - ERROR! Unsuppoted destination texture format: %s !",
            pGlobalIGraph->GetFormatName(texture_format));
      }
      reg.texture->Unlock();
      reg.texture->UpdateToVRAM(NULL);
   }
   show->decoded_frame_num++;
   return S_OK;
}
