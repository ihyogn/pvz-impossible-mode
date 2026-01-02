#ifndef __WFMMUSICINTERFACE_H__
#define __WFMMUSICINTERFACE_H__

#include "MusicInterface.h"
#include <map>
#include <string>
#include <windows.h>
#include <windows.h>
#include <oleauto.h>
#include <propidl.h>
#include <oaidl.h>
#include <ocidl.h>
#include <propvarutil.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

#pragma comment(lib, "mf.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "propsys.lib")

namespace Sexy
{

class WMFMusicInfo
{
public:
	std::string             mFileName;
	IMFMediaSession*        mMediaSession;
	IMFTopology*            mTopology;
	IMFMediaSource*         mMediaSource;
	IMFSimpleAudioVolume*   mVolumeControl;
	double                  mVolume;
	double                  mVolumeAdd;
	double                  mVolumeCap;
	bool                    mStopOnFade;
	bool                    mIsPlaying;
	bool                    mIsPaused;
	bool                    mIsLoaded;
	bool                    mTopologyReady;

public:
	WMFMusicInfo();
	~WMFMusicInfo();
};

typedef std::map<int, WMFMusicInfo*> WMFMusicMap;

class WMFMusicInterface : public MusicInterface
{
public:
	WMFMusicMap             mMusicMap;
	int                     mMaxMusicVolume;
	double                  mGlobalVolume;
	bool                    mIsInitialized;

public:
	WMFMusicInterface(HWND theHWnd);
	virtual ~WMFMusicInterface();

	virtual bool            LoadMusic(int theSongId, const std::string& theFileName);
	virtual void            PlayMusic(int theSongId, int theOffset = 0, bool noLoop = false);
	virtual void            StopMusic(int theSongId);
	virtual void            StopAllMusic();
	virtual void            UnloadMusic(int theSongId);
	virtual void            UnloadAllMusic();
	virtual void            PauseAllMusic();
	virtual void            ResumeAllMusic();
	virtual void            PauseMusic(int theSongId);
	virtual void            ResumeMusic(int theSongId);
	virtual void            FadeIn(int theSongId, int theOffset = -1, double theSpeed = 0.002, bool noLoop = false);
	virtual void            FadeOut(int theSongId, bool stopSong = true, double theSpeed = 0.004);
	virtual void            FadeOutAll(bool stopSong = true, double theSpeed = 0.004);
	virtual void            SetSongVolume(int theSongId, double theVolume);
	virtual void            SetSongMaxVolume(int theSongId, double theMaxVolume);
	virtual bool            IsPlaying(int theSongId);

	virtual void            SetVolume(double theVolume);
	virtual void            SetMusicAmplify(int theSongId, double theAmp);
	virtual void            Update();

private:
	void                    InitializeWMF();
	void                    ShutdownWMF();
	void                    CreateTopology(WMFMusicInfo* theMusicInfo);
	void                    HandleMediaSessionEvent(WMFMusicInfo* theMusicInfo);
	void                    GetVolumeControl(WMFMusicInfo* theMusicInfo);
	std::string             GetFullPath(const std::string& theFileName);
};

}

#endif //__WFMMUSICINTERFACE_H__

