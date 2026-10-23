// Video playback interface (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (0x1009d670, 30 entries): LS3D's order (LS3DF keeps AddRef) plus one new
// method at slot 18 (UpdateFrame, name not known). Signatures from the LS3D mangled names.
// Member names are not known unless noted; they describe what the code does with them.
// GetVolume, GetDecodedFrameNum and AC3IsPlaying are inline: their code is at the end of IShow's code, in vtable
// order, where VC6 puts inline virtual functions (emitted with the vtable).
// Open plays three kinds of files: .ogg (Ogg Vorbis sound, streamed into a DirectSound buffer by a thread),
// .bik (Bink video) and all others through DirectShow (.avi with the texture renderer of IShow.cpp).

#ifndef __ISHOW_H
#define __ISHOW_H

#include <windows.h>
#include "LS3D.h"
#include "C_list.h"
#include "IGraph\IGraph_i.h"

#ifdef GHIDRA_TYPES
struct ITexture;              //the C parser knows no class (only a pointer is needed here)
#endif

                              //part of the video frame, drawn with its own texture; returned by GetRegions;
                              // member names are guesses
struct REGION_STRUCT{
   ITexture *texture;
   TLVERTEX verts[4];         //screen rectangle (triangle strip order), set by m_PrepareVerts
   int x, y;                  //+0x84, position in the video frame, in pixels
   int size_x, size_y;
};

                              //Bink video of binkw32.dll (Bink SDK names); only the members used here
struct BINK{
   unsigned int Width;
   unsigned int Height;
   unsigned int Frames;
   unsigned int FrameNum;
   char unknown_10[0x2bc - 0x10];
                              //+0x2bc, +0x2c0: SetCurrentPos and GetCurrentPos convert between frames and
                              // milliseconds with them (frame = ms * unknown_2c0 / (unknown_2bc * 0.001));
                              // Bink SDK names not known
   unsigned int unknown_2bc;
   unsigned int unknown_2c0;
};

                              //IShow::flags: Open's flags (only ITC_TRUECOLOR is used: 32-bit textures) and the
                              // play state; names are guesses
#define SHOWF_SOUND_FILLED    0x08000000  //.ogg: the sound buffer was filled from the current position
#define SHOWF_PAUSED          0x10000000
#define SHOWF_PLAYING         0x20000000
#define SHOWF_SOUND_END       0x40000000  //.ogg: the whole stream is decoded
#define SHOWF_OGG             0x80000000  //an .ogg file is open

                              //GetEvent results; names are guesses
#define SHOW_EVENT_PLAYING    0
#define SHOW_EVENT_END        1
#define SHOW_EVENT_PAUSED     2

#ifndef GHIDRA_TYPES

struct IGraphBuilder;
struct IMediaControl;
struct IMediaSeeking;
struct IBasicAudio;
struct IMediaEvent;
struct IDirectSoundNotify;
struct IDirectSoundBuffer8;
struct OggVorbis_File;

class IShow{
   IGraphBuilder *graph_builder; //+0x04, DirectShow filter graph, made by the first Open of a DirectShow file
   IMediaControl *media_control;
   IMediaSeeking *media_seeking;
   int unknown_10;            //not set by the constructor
   IBasicAudio *basic_audio;
   IMediaEvent *media_event;
   BINK *bink;                //+0x1c, NULL = no Bink video
   bool init;                 //+0x20
   int ref;                   //+0x24
   unsigned int flags;        //+0x28, SHOWF_... and the flags of Open
   RECT rect;                 //+0x2c, returned by GetRect
   float volume;              //+0x3c
   C_list<REGION_STRUCT> regions;   //+0x40
   class CTextureRenderer *texture_renderer; //+0x50, video renderer made by m_CreateCTextureRenderer
   int decoded_frame_num;     //+0x54, returned by GetDecodedFrameNum
   int ac3_stream;            //+0x58, EAX-AC3 stream, -1 = none
   bool ac3_device_open;      //+0x5c
   bool ac3_paused;           //+0x5d
   bool ac3_finished;         //+0x5e, set by the AC3 callback at the end of the stream
                              //.ogg sound:
   DWORD sound_thread_id;     //+0x60
   HANDLE sound_thread;       //+0x64, SoundThreadProc
   HANDLE sound_event;        //+0x68, set when the play cursor passes a block end
   IDirectSoundNotify *sound_notify;   //+0x6c
   IDirectSoundBuffer8 *sound_buffer;  //+0x70
   int num_blocks_played;     //+0x74, blocks of sound_buffer played since the last fill of the whole buffer
   int write_pos;             //+0x78, position in sound_buffer up to which it is filled
   DWORD sound_buffer_size;   //+0x7c
   bool filling;              //+0x80, m_FillSoundBuffer is running
   OggVorbis_File *ogg_file;  //+0x84
   int ogg_handle;            //+0x88, rw_data file handle of the .ogg file, -1 after the constructor

   IShow();
   ~IShow();                  //private in LS3D (??1IShow@@AAE@XZ)

//----------------------------
                              //decode 'size' bytes of the .ogg stream to 'dst' (advanced); after the end of the
                              // stream the rest is filled with 0 and SHOWF_SOUND_END is set; 'bitstream' for
                              // ov_read
   inline void m_DecodeOgg(char *&dst, int size, int *bitstream);

//----------------------------
                              //Bink: show the next frame if it is time for it (stop at the last frame)
   inline void m_UpdateBinkFrame();

   friend class CTextureRenderer;
   friend class IGraph;
   friend D3DFORMAT __cdecl CreateRegions(int size_x, int size_y, IShow *show);
   friend void __cdecl CopyFrameToAllTextures(IShow *show);
   friend DWORD WINAPI SoundThreadProc(void *param);
   friend void __stdcall AC3CallbackFn(unsigned int stream, int event);
public:
                              //decode the .ogg stream into the sound buffer: all of it ('all'), or the part from
                              // write_pos to the play cursor
   void m_FillSoundBuffer(bool all);

//----------------------------
                              //set the screen rectangles of the regions, from 'rect' and the video size
   void m_PrepareVerts();

//----------------------------
                              //build the DirectShow graph of an .avi file with the texture renderer (and the
                              // DirectSound renderer for its sound)
   long m_CreateCTextureRenderer(unsigned short *file_name);

   virtual int I3DAPI AddRef();
   virtual int I3DAPI Release();
   virtual bool I3DAPI IsInit();
   virtual LS3D_RESULT I3DAPI Open(const char *name, unsigned int flags);
   virtual void I3DAPI Close();
   virtual LS3D_RESULT I3DAPI Play();
   virtual LS3D_RESULT I3DAPI Stop();
   virtual LS3D_RESULT I3DAPI Pause();
   virtual LS3D_RESULT I3DAPI SetRect(RECT *rc);
   virtual LS3D_RESULT I3DAPI GetRect(RECT *rc);
   virtual LS3D_RESULT I3DAPI GetVideoRect(RECT *rc);
                              //SHOW_EVENT_..., (unsigned)-1 if not open
   virtual unsigned int I3DAPI GetEvent();
   virtual LS3D_RESULT I3DAPI SetCurrentPos(unsigned int pos);
   virtual LS3D_RESULT I3DAPI GetCurrentPos(unsigned int *pos);
   virtual LS3D_RESULT I3DAPI SetVolume(float volume);
// LS3DF 0x10075820
   virtual float I3DAPI GetVolume(){ return volume; }
   virtual int I3DAPI GetRegionCnt();
   virtual REGION_STRUCT *I3DAPI GetRegions();
                              //not in LS3D, name is a guess: Bink: show the next frame if it is time for it
   virtual LS3D_RESULT I3DAPI UpdateFrame();
   virtual LS3D_RESULT I3DAPI RenderCurrentFrame();
   virtual LS3D_RESULT I3DAPI RenderVideoUntilKeyPressOrEnd();
// LS3DF 0x10075830
   virtual int I3DAPI GetDecodedFrameNum(){ return decoded_frame_num; }
   virtual LS3D_RESULT I3DAPI AC3Open(const char *name, unsigned int flags);
   virtual void I3DAPI AC3Close();
   virtual LS3D_RESULT I3DAPI AC3Play(bool loop);
// LS3DF 0x10075840
   virtual bool I3DAPI AC3IsPlaying(){ return !ac3_finished; }
   virtual LS3D_RESULT I3DAPI AC3Stop();
   virtual LS3D_RESULT I3DAPI AC3Pause();
   virtual LS3D_RESULT I3DAPI AC3SetCurrentTime(int time);
   virtual LS3D_RESULT I3DAPI AC3GetCurrentTime(int *time);
};

#endif   //!GHIDRA_TYPES

#endif
