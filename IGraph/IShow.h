// Video playback interface (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (0x1009d670, 30 entries): LS3D's order (LS3DF keeps AddRef) plus one new
// method at slot 20 (name not known). Signatures from the LS3D mangled names.
// Member names are not known unless noted; they describe what the code does with them.
// GetVolume, GetDecodedFrameNum and AC3IsPlaying are inline: their code is at the end of IShow's code, in vtable
// order, where VC6 puts inline virtual functions (emitted with the vtable).

#ifndef __ISHOW_H
#define __ISHOW_H

#include <windows.h>
#include "LS3D.h"

struct REGION_STRUCT;

#ifndef GHIDRA_TYPES

class IShow{
   char unknown_04[0x1c];
   bool init;                 //+0x20
   int ref;                   //+0x24
   int unknown_28;
   RECT rect;                 //+0x2c, returned by GetRect
   float volume;              //+0x3c
   REGION_STRUCT *regions;    //+0x40
   char unknown_44[0xc];
   class CTextureRenderer *texture_renderer; //+0x50, video renderer made by m_CreateCTextureRenderer
   int decoded_frame_num;     //+0x54, returned by GetDecodedFrameNum
   int ac3_stream;            //+0x58, EAX-AC3 stream, -1 = none
   bool ac3_device_open;      //+0x5c
   bool ac3_paused;           //+0x5d
   bool ac3_finished;         //+0x5e, set by the AC3 callback at the end of the stream

   friend class CTextureRenderer;
public:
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
   virtual unsigned int I3DAPI GetEvent();
   virtual LS3D_RESULT I3DAPI SetCurrentPos(unsigned int pos);
   virtual LS3D_RESULT I3DAPI GetCurrentPos(unsigned int *pos);
   virtual LS3D_RESULT I3DAPI SetVolume(float volume);
// LS3DF 0x10075820
   virtual float I3DAPI GetVolume(){ return volume; }
   virtual int I3DAPI GetRegionCnt();
   virtual REGION_STRUCT *I3DAPI GetRegions();
   virtual LS3D_RESULT I3DAPI RenderCurrentFrame();
   virtual LS3D_RESULT I3DAPI RenderVideoUntilKeyPressOrEnd();
   virtual void I3DAPI Unknown20();  //LS3DF 0x10074d70; not in LS3D, name and signature not known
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
