// Sound frames (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_sound 0x1009ce78, 37 entries). Differences to LS3D: no AddRef and
// DebugDraw; IsPlaying takes a bool; SetVelocity takes a reference; slot 36 (UpdateSound) is new.

#ifndef __I3D_SOUND_H
#define __I3D_SOUND_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

#ifndef GHIDRA_TYPES

                              //empty enums are not valid C (Ghidra parser)
enum I3D_SOUNDTYPE{
   I3DSOUND_NULL = 0,         //name and value are a guess (allowed for sounds that are not 3D)
   I3DSOUND_POINT = 1,        //names from Insanity3D; volume by the distance (m_UpdateSound)
   I3DSOUND_SPOT = 2,         //volume by the distance and the cone
   I3DSOUND_AMBIENT = 3,      //value from the SetSoundType warnings; always full volume
};

class ISND_3Dsound;
class ISND_source;
class I3D_sector;
class I3D_area;

                              //snd_flags; names from Insanity3D (other values there), meaning from the code
#define SNDF_UPDATEPOS     1  //Render: the frame changed
#define SNDF_UPDATEDIR     2
#define SNDF_UPDATERANGE   4  //name is a guess; set by SetRange
#define SNDF_UPDATEVOLUME  8  //names of the following ones are a guess
#define SNDF_UPDATEOUTVOL  0x10
#define SNDF_UPDATEFREQ    0x20
#define SNDF_UPDATECONE    0x40
#define SNDF_UPDATESCALE   0x80     //Render: the frame changed (world scale)
#define SNDF_UPDATETYPE    0x100
#define SNDF_IN_SECTOR     0x200    //SetOn: the camera is in one of the sound's sectors (name is a guess)
#define SNDF_IN_AREA       0x400    //SetOn: one of the sound's areas is active (name is a guess)
#define SNDF_OUT_AREA      0x800    //cleared with SNDF_IN_AREA (meaning not known)
#define SNDF_PLAYING       0x1000   //SetOn: the voice plays (name is a guess)
#define SNDF_UPDATEVELOCITY 0x2000  //set by SetVelocity (name is a guess)
#define SNDF_OPEN          0x21ff   //set by Open: all SNDF_UPDATE* and more (meaning of the rest not known)

                              //voice_flags (names are a guess)
#define SNDVF_LOOP         0x100
#define SNDVF_3D           0x200 //sound opened as 3D; else it can only be ambient

                              //sound_state values; meaning from the code, names are a guess
#define SNDSTATE_STOPPED   1
#define SNDSTATE_PLAYING   2
#define SNDSTATE_3         3  //voice not used: time is counted by pause_time and play_offset
#define SNDSTATE_4         4  //like SNDSTATE_3, but SetCurrTime also sets the voice time
#define SNDSTATE_NO_CAMERA 5  //SetOn(true) without a current camera

class I3D_sound: public I3D_frame{
   friend class I3D_sector;   //DeleteSound changes sound_sectors
   friend class I3D_area;     //DeleteSound changes sound_areas
   friend class ISND_driver;  //SetVolume sets SNDF_UPDATEVOLUME
protected:
   unsigned int snd_flags;    //+0x140, SNDF_* (member names from Insanity3D)
   unsigned char sound_state; //+0x144, SNDSTATE_*
   unsigned int priority;     //+0x148, priority of the voice's Play (name is a guess)
   int unknown_14c;           //meaning of the unknown members not known
   unsigned int start_time;   //+0x150, timeGetTime() at play start minus the start offset
   unsigned int pause_time;   //+0x154, timeGetTime() at SetCurrTime in SNDSTATE_3/4
   unsigned int play_offset;  //+0x158, play time set by SetCurrTime
   ISND_3Dsound *voice;       //+0x15c, NULL if no voice
   ISND_source *snd_src;      //+0x160
   bool loop;                 //+0x164
                              //SetRange/GetRange values: full volume up to range_1, volume range_4 at
                              // range_3 (0 = range_1, 1 = range_2), silent at range_2
   float range_1;             //+0x168
   float scaled_range_1;      //+0x16c, range_1 times the world scale (names of the scaled_* are guesses)
   float range_2;             //+0x170
   float scaled_range_2;      //+0x174
   float scaled_range_2_2;    //+0x178, scaled_range_2 squared
   float range_3;             //+0x17c
   float scaled_range_3;      //+0x180, distance from the frame where the volume is range_4
   float range_4;             //+0x184
   float out_vol;             //+0x188
   float volume;              //+0x18c
   float voice_volume;        //+0x190, volume set to the voice (name is a guess)
   float frequency;           //+0x194
   unsigned int voice_flags;  //+0x198, SNDVF_*
   I3D_SOUNDTYPE sound_type;  //+0x19c
   float cone_in;             //+0x1a0
   float cos_cone_in;         //+0x1a4, cos(cone_in / 2)
   float cone_out;            //+0x1a8
   float cos_cone_out;        //+0x1ac, cos(cone_out / 2)
                              //sector and area switching (Render; names are guesses)
   I3D_sector *fade_sector;   //+0x1b0, sector the camera entered or left
   float area_fade;           //+0x1b4, -1 = none
   unsigned int area_switch_time;   //+0x1b8, timeGetTime() when the camera entered or left an area
   unsigned int area_fade_time;     //+0x1bc, switch fade time of the area
   S_vector velocity;         //+0x1c0, set by SetVelocity
   C_list<I3D_sector*> sound_sectors;  //+0x1cc, sectors the sound is in (name from Insanity3D)
   C_list<I3D_area*> sound_areas;      //+0x1dc, areas the sound is in (name is a guess)

private:
   friend class I3D_driver;
   I3D_sound();

//----------------------------
// Pause: stop the voice and count the play time by pause_time and play_offset (inline in LS3DF; name is
// ours; defined inline in I3d_sound.cpp).
   void m_Pause();

//----------------------------
// Volume by the distance from the camera, see range_1 .. range_4 (inline in LS3DF; name is ours).
   float m_GetRangeVolume(float dist) const{
      if(dist <= scaled_range_1)
         return 1.0f;
      if(dist <= scaled_range_3)
         return (1.0 - range_4) * (1.0 - (dist - scaled_range_1) / (scaled_range_3 - scaled_range_1)) +
            range_4;
      return (1.0 - (dist - scaled_range_3) / (scaled_range_2 - scaled_range_3)) * range_4;
   }

//----------------------------
// Update the voice from the sound's settings and the camera: volume by distance, cone, sector and area
// fades, position, direction; pause the sound when it can't be heard.
   void m_UpdateSound();

public:
//----------------------------
// Set sound_state (LS3D's version also counts the paused sounds, LS3DF's does not).
   void m_SetState(unsigned char state);

//----------------------------
// From another sound: stop, open the same file and copy the settings. Then copy the frame.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
// LS3DF 0x100577c0 I3D_sound::`scalar deleting destructor'
   virtual ~I3D_sound();      //LS3D: ??_GI3D_sound@@EAEPAXI@Z
   virtual void SaveImage();
   virtual void LoadImage();
public:
   virtual LS3D_RESULT I3DAPI Open(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb_proc,
      void *cb_context);
   virtual bool I3DAPI IsPlaying(bool) const;   //LS3DF slot 21 (0x10057c40); name and const from LS3D
   virtual void I3DAPI SetSoundType(I3D_SOUNDTYPE);
   virtual void I3DAPI SetRange(float, float, float, float);
   virtual void I3DAPI SetCone(float, float);
   virtual void I3DAPI SetOutVol(float);
   virtual void I3DAPI SetVolume(float);
   virtual void I3DAPI SetLoop(bool);
   virtual LS3D_RESULT I3DAPI SetCurrTime(unsigned int);
   virtual void I3DAPI SetFrequency(float);
   virtual void I3DAPI GetRange(float&, float&, float&, float&) const;
   virtual void I3DAPI GetCone(float&, float&) const;
   virtual unsigned int I3DAPI GetCurrTime() const;
   virtual unsigned int I3DAPI GetPlayTime() const;
                              //SetOn(bool) overrides I3D_frame's slot; declared here because VC6 puts the new
                              //SetOn(bool, bool) where the first SetOn of the class is declared
   virtual void I3DAPI SetOn(bool on);
   virtual void I3DAPI SetOn(bool on, bool);
   virtual void I3DAPI SetVelocity(const S_vector&);
                              //update the voice now (m_UpdateSound); the game calls it after SetCurrTime and
                              // Update (name is a guess)
   virtual void I3DAPI UpdateSound();
                              //Insanity3D name; a reference: Renderer.exe's copy 0x47ae20
   const float &GetVolume() const{ return volume; }
                              //names from Insanity3D; GetVoiceFlags, SetPriority: names ours
   const float &GetOutVol() const{ return out_vol; }
   ISND_source *GetSoundSource() const{ return snd_src; }
   bool IsLoop() const{ return loop; }
   unsigned int GetVoiceFlags() const{ return voice_flags; }
   void SetPriority(unsigned int p){ priority = p; }
};

#endif   //!GHIDRA_TYPES

#endif
