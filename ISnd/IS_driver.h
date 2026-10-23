// Sound driver (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Virtual methods in LS3DF vtable order (ISND_driver 0x1009da88, 15 entries; same as LS3D). VC6 puts overloaded
// virtual functions into the vtable in reverse declaration order. Only the members used by decompiled code are
// declared.

#ifndef __IS_DRIVER_H
#define __IS_DRIVER_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"
#include "C_list.h"

                              //member names from Insanity3D
struct ISND_INIT{
   int mix_frequency;
   int num_channels;
   int bits_per_second;
   unsigned int flags;
   void *hwnd;
};

                              //stream callback event: the stream ended (name is a guess; the other events are
                              // not known)
#define EAXAC3_EVENT_END      1

                              //function table of the EAX-AC3 library (eaxac3.lib); its real name and layout
                              // are not known: only the entries IShow uses are named, after their use. The
                              // pointers have no calling convention, so /Gr makes them __fastcall (LS3DF passes
                              // the arguments in ecx, edx)
struct S_eaxac3_functions{
   void *unknown_00[4];
   long (*OpenPlaybackDevice)(int device);   //+0x10
   long (*ClosePlaybackDevice)(int device);  //+0x14
   void *unknown_18;
                              //+0x1c, +0x20: stream position (IShow::AC3GetCurrentTime, AC3SetCurrentTime);
                              // the meaning of 'unknown' (always 0) is not known
   long (*GetStreamTime)(int stream, int unknown, int *time);
   long (*SetStreamTime)(int stream, int unknown, int time);
                              //+0x24, open 'name' on 'device'; 'callback' gets the stream events
                              // (EAXAC3_EVENT_...); the meaning of 'unknown' (always 0) is not known
   long (*OpenStream)(int device, int *stream, void (__stdcall *callback)(unsigned int stream, int event),
      const char *name, int unknown);
   long (*CloseStream)(int stream);          //+0x28
   void *unknown_2c;
   long (*PlayStream)(int stream, int loop); //+0x30
   long (*StopStream)(int stream);           //+0x34
   long (*PauseStream)(int stream);          //+0x38
   long (*ResumeStream)(int stream);         //+0x3c
};

                              //ISND_driver::flags (Init flags; names and meanings are guesses)
#define ISNDF_NO_EAX             0x00000010 //don't create DirectSound through EAX Unified, don't look for EAX 3
#define ISNDF_NO_HARDWARE        0x00000020 //no hardware buffers: static buffers, no sound management
#define ISNDF_SPEAKERS_HEADPHONES 0x00000400   //speaker configuration to set; none = keep Windows' one
#define ISNDF_SPEAKERS_STEREO    0x00000800
#define ISNDF_SPEAKERS_QUAD      0x00001000
#define ISNDF_SPEAKERS_5_1       0x00002000
#define ISNDF_SOUND_MANAGEMENT   0x00100000 //the engine shares the claimed 3D hardware channels between the
                              // sounds (by priority), not DirectSound's voice management
#define ISNDF_EAX3               0x00200000 //EAX 3 is available

                              //open and play flags (names and values from Insanity3D; I3D_sound::Open uses them)
#define ISND_PRELOAD             0x00000008  //load into a system memory buffer
#define ISND_FREQUENCY           0x00000010  //frequency adjustable
#define ISND_SYSMEM              0x00000040  //alloc buffer in system memory
#define ISND_LOOP               0x00000100
#define ISND_3DBUFFER            0x00000200  //buffer with 3D capabilities
#define ISND_NOREWIND            0x00000400  //when starting play, don't rewind buffer

extern bool ISndIsInit;       //true between Init and Close (LS3D name)

#ifndef GHIDRA_TYPES

class ISND_source;
class ISND_sound;
class ISND_3Dsound;
class ISND_3Dlistener;

                              //sound management (ISNDF_SOUND_MANAGEMENT); names are guesses
                              //sound playing in a claimed channel
struct S_snd_playing{
   ISND_sound *snd;
   IDirectSoundBuffer8 *lpDSB8;
   unsigned int priority;     //from ISND_sound::Play
   unsigned int loop;         //ISND_LOOP or 0
   DWORD start_time;          //timeGetTime() at the sound's time 0
};

                              //sound which has no channel: it got none in Play, or it was stopped to free its
                              // channel for a sound with a higher priority
struct S_snd_waiting{
   ISND_sound *snd;
   IDirectSoundBuffer8 *lpDSB8;
   unsigned int priority;     //from ISND_sound::Play
   DWORD play_pos;            //play cursor when added (IDirectSoundBuffer::GetCurrentPosition, in bytes)
   DWORD wait_time;           //timeGetTime() when added
   unsigned int loop;         //ISND_LOOP or 0
};

extern int snd_num_channels;  //3D hardware channels claimed by Init; 0 = no sound management
extern C_list<S_snd_playing> snd_playing;
extern C_list<S_snd_waiting> snd_waiting;

//----------------------------
// Sound management, called by IGraph::Present every frame: free the channels of sounds that ended, drop
// waiting sounds that would have ended, and play the waiting sound with the highest priority if a channel is
// free. The name is a guess.
void UpdateSoundManagement();

class ISND_driver{
   int unknown_04;
   int unknown_08;            //1 after construction
   IDirectSound8 *lpDS8;      //+0x0c, DirectSound object (IShow makes its sound buffers with it)
   IKsPropertySet *eax_property_set;   //+0x10, EAX properties (name from Insanity3D)
   IDirectSound3DBuffer *ds_property;  //+0x14, 3D buffer that gives eax_property_set (name from Insanity3D)
   HMODULE h_eax_ac3;         //+0x18, freed by Close (name is a guess; LS3D: EAXAC3.DLL)
   int unknown_1c;
   S_eaxac3_functions *eax_ac3;  //+0x20, NULL without EAX-AC3 (name is a guess)
   int unknown_24;
   IDirectSoundBuffer *lpDSP; //+0x28, primary buffer (name from Insanity3D)
   IDirectSound3DListener8 *ds_listener8;  //+0x2c, used by ISND_3Dlistener::Update
   unsigned int flags;        //+0x30, Init flags ISNDF_... (name is a guess)
   float volume;             //+0x34, global volume (name from Insanity3D)
   unsigned int max_frequency;   //+0x38, frequency range of the secondary buffers (DSCAPS; set by Init, names
   unsigned int min_frequency;   //+0x3c  are guesses)
   C_list<ISND_source*> sources; //+0x40, created sources; Close lists the unreleased ones (name is a guess)
   int unknown_50;
   int unknown_54;

   ISND_driver();             //private in LS3D (??0ISND_driver@@AAE@XZ)
   ~ISND_driver();            //private in LS3D (??1ISND_driver@@AAE@XZ)

//----------------------------
// Create eax_property_set (through ds_property, a small static 3D buffer), turn on sound management and check
// for EAX 3. Returns 0 when there is no property set.
   int m_CreatePropertySet();

//----------------------------
// Create DirectSound (through EAX Unified if possible), read its frequency range and free 3D channels, create
// the primary buffer and the listener, and set the EAX 3 default room and the speaker configuration.
   bool InitDSound(void *hwnd, int mix_frequency, int num_channels, int bits_per_second, unsigned int flags);

   friend class BreBre;       //creates and deletes it (Globals.cpp)
   friend class ISND_3Dlistener;
   friend class I3D_scene;    //m_UpdateSoundProperties reads flags
   friend class ISND_sound;
   friend class ISND_source;  //Open creates the buffer, the destructor removes the source from sources
   friend class I3D_sound;    //Open shares the sources
   friend class IShow;
   friend void UpdateSoundManagement();
public:
   virtual LS3D_RESULT I3DAPI Init(void *hwnd, int mix_frequency, int num_channels, int bits_per_second,
      unsigned int flags);
   virtual LS3D_RESULT I3DAPI Init(ISND_INIT *init);
   virtual void I3DAPI Close();
   virtual bool I3DAPI IsInit() const;
   virtual LS3D_RESULT I3DAPI InitBuffer(int mix_frequency, int num_channels, int bits_per_second);
   virtual LS3D_RESULT I3DAPI SetVolume(float volume);
   virtual LS3D_RESULT I3DAPI GetCaps(unsigned int *const caps) const;
   virtual ISND_source *I3DAPI CreateSource();
   virtual LS3D_RESULT I3DAPI CreateSource(ISND_source **ret);
   virtual ISND_sound *I3DAPI CreateSound();
   virtual LS3D_RESULT I3DAPI CreateSound(ISND_sound **ret);
   virtual ISND_3Dsound *I3DAPI Create3DSound();
   virtual LS3D_RESULT I3DAPI Create3DSound(ISND_3Dsound **ret);
   virtual ISND_3Dlistener *I3DAPI CreateListener();
   virtual LS3D_RESULT I3DAPI CreateListener(ISND_3Dlistener **ret);
};

#endif   //!GHIDRA_TYPES

#endif
