#ifndef __WMPMUSICINTERFACE_H__
#define __WMPMUSICINTERFACE_H__

#include "MusicInterface.h"
#include <map>
#include <string>
#include <windows.h>
#include <comdef.h>

// Forward declarations for Windows Media Player COM interfaces
struct IWMPPlayer;
struct IWMPControls;
struct IWMPMedia;
struct IWMPPlaylist;

// CLSID and IID definitions
// {6BF52A50-394A-11D3-B153-00C04F79FAA6}
static const CLSID CLSID_WMPPlayer = {0x6BF52A50, 0x394A, 0x11D3, {0xB1, 0x53, 0x00, 0xC0, 0x4F, 0x79, 0xFA, 0xA6}};
// {6BF52A51-394A-11D3-B153-00C04F79FAA6}
static const IID IID_IWMPPlayer = {0x6BF52A51, 0x394A, 0x11D3, {0xB1, 0x53, 0x00, 0xC0, 0x4F, 0x79, 0xFA, 0xA6}};

// WMP PlayState enum
enum WMPPlayState
{
	wmppsUndefined = 0,
	wmppsStopped = 1,
	wmppsPaused = 2,
	wmppsPlaying = 3,
	wmppsScanForward = 4,
	wmppsScanReverse = 5,
	wmppsBuffering = 6,
	wmppsWaiting = 7,
	wmppsMediaEnded = 8,
	wmppsTransitioning = 9,
	wmppsReady = 10,
	wmppsReconnecting = 11,
	wmppsLast = 12
};

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace Sexy
{

class WMPMusicInfo
{
public:
	std::string             mFileName;
	IWMPPlayer*             mPlayer;
	double                  mVolume;
	double                  mVolumeAdd;
	double                  mVolumeCap;
	bool                    mStopOnFade;
	bool                    mIsPlaying;
	bool                    mIsPaused;
	bool                    mIsLoaded;

public:
	WMPMusicInfo();
	~WMPMusicInfo();
};

typedef std::map<int, WMPMusicInfo*> WMPMusicMap;

class WMPMusicInterface : public MusicInterface
{
public:
	WMPMusicMap             mMusicMap;
	int                     mMaxMusicVolume;
	double                  mGlobalVolume;
	bool                    mIsInitialized;

public:
	WMPMusicInterface(HWND theHWnd);
	virtual ~WMPMusicInterface();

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
	void                    InitializeCOM();
	void                    ShutdownCOM();
	std::string             GetFullPath(const std::string& theFileName);
};

}

#endif //__WMPMUSICINTERFACE_H__

