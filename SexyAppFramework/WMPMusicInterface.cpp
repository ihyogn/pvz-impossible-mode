#include "WMPMusicInterface.h"
#include "../PakLib/PakInterface.h"
#include "Common.h"
#include <windows.h>
#include <shlwapi.h>
#include <algorithm>
#include <cctype>

#pragma comment(lib, "shlwapi.lib")

using namespace Sexy;

WMPMusicInfo::WMPMusicInfo()
{
	mPlayer = NULL;
	mVolume = 1.0;
	mVolumeAdd = 0.0;
	mVolumeCap = 1.0;
	mStopOnFade = false;
	mIsPlaying = false;
	mIsPaused = false;
	mIsLoaded = false;
}

WMPMusicInfo::~WMPMusicInfo()
{
	if (mPlayer)
	{
		mPlayer->stop();
		mPlayer->Release();
		mPlayer = NULL;
	}
}

WMPMusicInterface::WMPMusicInterface(HWND theHWnd)
{
	mMaxMusicVolume = 100;
	mGlobalVolume = 1.0;
	mIsInitialized = false;
	InitializeCOM();
}

WMPMusicInterface::~WMPMusicInterface()
{
	StopAllMusic();
	UnloadAllMusic();
	ShutdownCOM();
}

void WMPMusicInterface::InitializeCOM()
{
	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE)
	{
		mIsInitialized = true;
	}
}

void WMPMusicInterface::ShutdownCOM()
{
	if (mIsInitialized)
	{
		CoUninitialize();
		mIsInitialized = false;
	}
}

std::string WMPMusicInterface::GetFullPath(const std::string& theFileName)
{
	// Get the base path
	std::string aFullPath = Sexy::GetFullPath(theFileName);
	
	// Convert to absolute path and normalize
	char aAbsPath[MAX_PATH];
	DWORD aPathLen = GetFullPathNameA(aFullPath.c_str(), MAX_PATH, aAbsPath, NULL);
	if (aPathLen > 0 && aPathLen < MAX_PATH)
	{
		// Normalize path separators
		for (DWORD i = 0; i < aPathLen; i++)
		{
			if (aAbsPath[i] == '/')
				aAbsPath[i] = '\\';
		}
		return std::string(aAbsPath);
	}
	
	// Fallback to original
	return aFullPath;
}

bool WMPMusicInterface::LoadMusic(int theSongId, const std::string& theFileName)
{
	if (!mIsInitialized)
		return false;

	// Check if already loaded
	if (mMusicMap.find(theSongId) != mMusicMap.end())
	{
		UnloadMusic(theSongId);
	}

	// Get full path
	std::string aFullPath = GetFullPath(theFileName);
	
	// Create Windows Media Player instance using COM
	IUnknown* aPlayerUnk = NULL;
	HRESULT hr = CoCreateInstance(CLSID_WMPPlayer, NULL, CLSCTX_INPROC_SERVER, IID_IUnknown, (void**)&aPlayerUnk);
	if (FAILED(hr) || !aPlayerUnk)
		return false;

	// Query for IWMPPlayer interface
	IWMPPlayer* aPlayer = NULL;
	hr = aPlayerUnk->QueryInterface(IID_IWMPPlayer, (void**)&aPlayer);
	aPlayerUnk->Release();
	
	if (FAILED(hr) || !aPlayer)
		return false;

	// Create music info
	WMPMusicInfo* aMusicInfo = new WMPMusicInfo();
	aMusicInfo->mFileName = aFullPath;
	aMusicInfo->mPlayer = aPlayer;
	aMusicInfo->mIsLoaded = true;

	mMusicMap[theSongId] = aMusicInfo;

	return true;
}

void WMPMusicInterface::PlayMusic(int theSongId, int theOffset, bool noLoop)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	if (!aMusicInfo || !aMusicInfo->mIsLoaded || !aMusicInfo->mPlayer)
		return;

	// Stop current playback
	StopMusic(theSongId);

	// Convert filename to BSTR for WMP
	std::string aFullPath = aMusicInfo->mFileName;
	int aSizeNeeded = MultiByteToWideChar(CP_UTF8, 0, aFullPath.c_str(), -1, NULL, 0);
	if (aSizeNeeded <= 0)
		return;

	wchar_t* aWidePath = new wchar_t[aSizeNeeded];
	MultiByteToWideChar(CP_UTF8, 0, aFullPath.c_str(), -1, aWidePath, aSizeNeeded);
	BSTR aBstrPath = SysAllocString(aWidePath);
	delete[] aWidePath;

	if (!aBstrPath)
		return;

	// Load the media file
	HRESULT hr = aMusicInfo->mPlayer->put_URL(aBstrPath);
	SysFreeString(aBstrPath);

	if (SUCCEEDED(hr))
	{
		// Set settings
		IWMPMedia* aMedia = NULL;
		hr = aMusicInfo->mPlayer->get_currentMedia(&aMedia);
		if (SUCCEEDED(hr) && aMedia)
		{
			// Set loop (if not noLoop)
			if (!noLoop)
			{
				IWMPPlaylist* aPlaylist = NULL;
				hr = aMusicInfo->mPlayer->get_currentPlaylist(&aPlaylist);
				if (SUCCEEDED(hr) && aPlaylist)
				{
					aPlaylist->put_loop(VARIANT_TRUE);
					aPlaylist->Release();
				}
			}
			aMedia->Release();
		}

		// Set volume
		SetSongVolume(theSongId, aMusicInfo->mVolume);

		// Start playback
		hr = aMusicInfo->mPlayer->controls->play();
		if (SUCCEEDED(hr))
		{
			aMusicInfo->mIsPlaying = true;
			aMusicInfo->mIsPaused = false;
		}
	}
}

void WMPMusicInterface::StopMusic(int theSongId)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	if (aMusicInfo && aMusicInfo->mPlayer && aMusicInfo->mIsPlaying)
	{
		aMusicInfo->mPlayer->controls->stop();
		aMusicInfo->mIsPlaying = false;
		aMusicInfo->mIsPaused = false;
	}
}

void WMPMusicInterface::StopAllMusic()
{
	WMPMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		WMPMusicInfo* aMusicInfo = anItr->second;
		if (aMusicInfo && aMusicInfo->mPlayer && aMusicInfo->mIsPlaying)
		{
			aMusicInfo->mPlayer->controls->stop();
			aMusicInfo->mIsPlaying = false;
			aMusicInfo->mIsPaused = false;
		}
		++anItr;
	}
}

void WMPMusicInterface::UnloadMusic(int theSongId)
{
	StopMusic(theSongId);

	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr != mMusicMap.end())
	{
		delete anItr->second;
		mMusicMap.erase(anItr);
	}
}

void WMPMusicInterface::UnloadAllMusic()
{
	StopAllMusic();
	for (WMPMusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
	{
		delete anItr->second;
	}
	mMusicMap.clear();
}

void WMPMusicInterface::PauseMusic(int theSongId)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	if (aMusicInfo && aMusicInfo->mPlayer && aMusicInfo->mIsPlaying && !aMusicInfo->mIsPaused)
	{
		aMusicInfo->mPlayer->controls->pause();
		aMusicInfo->mIsPaused = true;
	}
}

void WMPMusicInterface::PauseAllMusic()
{
	for (WMPMusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
	{
		WMPMusicInfo* aMusicInfo = anItr->second;
		if (aMusicInfo && aMusicInfo->mPlayer && aMusicInfo->mIsPlaying && !aMusicInfo->mIsPaused)
		{
			aMusicInfo->mPlayer->controls->pause();
			aMusicInfo->mIsPaused = true;
		}
	}
}

void WMPMusicInterface::ResumeAllMusic()
{
	for (WMPMusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
	{
		WMPMusicInfo* aMusicInfo = anItr->second;
		if (aMusicInfo && aMusicInfo->mPlayer && aMusicInfo->mIsPaused)
		{
			aMusicInfo->mPlayer->controls->play();
			aMusicInfo->mIsPaused = false;
		}
	}
}

void WMPMusicInterface::ResumeMusic(int theSongId)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	if (aMusicInfo && aMusicInfo->mPlayer && aMusicInfo->mIsPaused)
	{
		aMusicInfo->mPlayer->controls->play();
		aMusicInfo->mIsPaused = false;
	}
}

void WMPMusicInterface::FadeIn(int theSongId, int theOffset, double theSpeed, bool noLoop)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	aMusicInfo->mVolumeAdd = theSpeed;
	aMusicInfo->mStopOnFade = noLoop;
	aMusicInfo->mVolume = 0.0;

	PlayMusic(theSongId, theOffset, noLoop);
}

void WMPMusicInterface::FadeOut(int theSongId, bool stopSong, double theSpeed)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	if (aMusicInfo && aMusicInfo->mIsPlaying && aMusicInfo->mVolume != 0.0)
	{
		aMusicInfo->mVolumeAdd = -theSpeed;
	}
	aMusicInfo->mStopOnFade = stopSong;
}

void WMPMusicInterface::FadeOutAll(bool stopSong, double theSpeed)
{
	WMPMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		WMPMusicInfo* aMusicInfo = anItr->second;
		if (aMusicInfo && aMusicInfo->mIsPlaying)
		{
			aMusicInfo->mVolumeAdd = -theSpeed;
		}
		aMusicInfo->mStopOnFade = stopSong;
		++anItr;
	}
}

void WMPMusicInterface::SetVolume(double theVolume)
{
	mGlobalVolume = theVolume;

	for (WMPMusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
	{
		SetSongVolume(anItr->first, anItr->second->mVolume);
	}
}

void WMPMusicInterface::SetSongVolume(int theSongId, double theVolume)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	aMusicInfo->mVolume = theVolume;

	if (aMusicInfo->mPlayer)
	{
		// WMP volume is 0-100
		long aFinalVolume = (long)(aMusicInfo->mVolume * mGlobalVolume * 100.0);
		aFinalVolume = max(0, min(100, aFinalVolume));
		aMusicInfo->mPlayer->put_volume(aFinalVolume);
	}
}

void WMPMusicInterface::SetSongMaxVolume(int theSongId, double theMaxVolume)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	aMusicInfo->mVolumeCap = theMaxVolume;
	aMusicInfo->mVolume = min(aMusicInfo->mVolume, theMaxVolume);

	SetSongVolume(theSongId, aMusicInfo->mVolume);
}

bool WMPMusicInterface::IsPlaying(int theSongId)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return false;

	WMPMusicInfo* aMusicInfo = anItr->second;
	if (!aMusicInfo || !aMusicInfo->mPlayer)
		return false;

	WMPPlayState aState;
	HRESULT hr = aMusicInfo->mPlayer->get_playState(&aState);
	if (SUCCEEDED(hr))
	{
		return (aState == wmppsPlaying);
	}

	return aMusicInfo->mIsPlaying && !aMusicInfo->mIsPaused;
}

void WMPMusicInterface::SetMusicAmplify(int theSongId, double theAmp)
{
	WMPMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMPMusicInfo* aMusicInfo = anItr->second;
	aMusicInfo->mVolumeCap = min(1.0, aMusicInfo->mVolumeCap * theAmp * 2.0);
	SetSongVolume(theSongId, aMusicInfo->mVolume);
}

void WMPMusicInterface::Update()
{
	for (WMPMusicMap::iterator anItr = mMusicMap.begin(); anItr != mMusicMap.end(); ++anItr)
	{
		WMPMusicInfo* aMusicInfo = anItr->second;

		if (aMusicInfo->mVolumeAdd != 0.0)
		{
			aMusicInfo->mVolume += aMusicInfo->mVolumeAdd;

			if (aMusicInfo->mVolume > aMusicInfo->mVolumeCap)
			{
				aMusicInfo->mVolume = aMusicInfo->mVolumeCap;
				aMusicInfo->mVolumeAdd = 0.0;
			}
			else if (aMusicInfo->mVolume < 0.0)
			{
				aMusicInfo->mVolume = 0.0;
				aMusicInfo->mVolumeAdd = 0.0;

				if (aMusicInfo->mStopOnFade)
					StopMusic(anItr->first);
			}

			SetSongVolume(anItr->first, aMusicInfo->mVolume);
		}

		// Update playing state
		if (aMusicInfo->mPlayer)
		{
			WMPPlayState aState;
			HRESULT hr = aMusicInfo->mPlayer->get_playState(&aState);
			if (SUCCEEDED(hr))
			{
				aMusicInfo->mIsPlaying = (aState == wmppsPlaying);
				aMusicInfo->mIsPaused = (aState == wmppsPaused);
			}
		}
	}
}

