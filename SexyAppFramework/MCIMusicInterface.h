#ifndef __MCIMUSICINTERFACE_H__
#define __MCIMUSICINTERFACE_H__

#include "MusicInterface.h"
#include <string>
#include <map>

namespace Sexy
{

class MCIMusicInfo
{
public:
	std::string				mFileName;
	std::string				mAlias;
	double					mVolume;
	double					mVolumeAdd;
	double					mVolumeCap;
	bool					mStopOnFade;
	bool					mIsPlaying;
	bool					mIsPaused;
	bool					mIsOpen;  // Track if MCI device is actually open

public:
	MCIMusicInfo();
};

typedef std::map<int, MCIMusicInfo> MCIMusicMap;

class MCIMusicInterface : public MusicInterface
{
public:	
	MCIMusicMap				mMusicMap;
	int						mMaxMusicVolume;
	double					mGlobalVolume;

public:
	MCIMusicInterface(HWND theHWnd);
	virtual ~MCIMusicInterface();
	
	virtual bool			LoadMusic(int theSongId, const std::string& theFileName);
	virtual void			PlayMusic(int theSongId, int theOffset = 0, bool noLoop = false);
	virtual void			StopMusic(int theSongId);
	virtual void			StopAllMusic();		
	virtual void			UnloadMusic(int theSongId);
	virtual void			UnloadAllMusic();
	virtual void			PauseAllMusic();
	virtual void			ResumeAllMusic();
	virtual void			PauseMusic(int theSongId);
	virtual void			ResumeMusic(int theSongId);	
	virtual void			FadeIn(int theSongId, int theOffset = -1, double theSpeed = 0.002, bool noLoop = false);
	virtual void			FadeOut(int theSongId, bool stopSong = true, double theSpeed = 0.004);
	virtual void			FadeOutAll(bool stopSong = true, double theSpeed = 0.004);
	virtual void			SetSongVolume(int theSongId, double theVolume);
	virtual void			SetSongMaxVolume(int theSongId, double theMaxVolume);
	virtual bool			IsPlaying(int theSongId);
	virtual void			SetVolume(double theVolume);
	virtual void			SetMusicAmplify(int theSongId, double theAmp);
	virtual void			Update();

	// Helper functions
	std::string				GetAliasForSong(int theSongId);
	void					SendMCICommand(const std::string& theCommand);
};

}

#endif //__MCIMUSICINTERFACE_H__

