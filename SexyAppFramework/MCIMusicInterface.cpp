#include "MCIMusicInterface.h"
#include "../PakLib/PakInterface.h"
#include "Common.h"
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <algorithm>
#include <cctype>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

#pragma comment(lib, "winmm.lib")

using namespace Sexy;

MCIMusicInfo::MCIMusicInfo()
{	
	mVolume = 1.0;  // Start at full volume
	mVolumeAdd = 0.0;
	mVolumeCap = 1.0;
	mStopOnFade = false;
	mIsPlaying = false;
	mIsPaused = false;
	mIsOpen = false;  // Device starts closed
}

MCIMusicInterface::MCIMusicInterface(HWND theHWnd)
{
	mMaxMusicVolume = 100;
	mGlobalVolume = 1.0;
}

MCIMusicInterface::~MCIMusicInterface()
{
	StopAllMusic();
	UnloadAllMusic();
}

std::string MCIMusicInterface::GetAliasForSong(int theSongId)
{
	char aBuf[64];
	sprintf(aBuf, "song%d", theSongId);
	return std::string(aBuf);
}

void MCIMusicInterface::SendMCICommand(const std::string& theCommand)
{
	char aReturnString[256];
	MCIERROR aError = mciSendStringA(theCommand.c_str(), aReturnString, sizeof(aReturnString), NULL);
	if (aError != 0)
	{
		// Suppress "device not open" errors - these are expected and harmless
		// MCI error code 287 (0x11F) is "The specified device is not open or is not recognized by MCI"
		// Common error codes to suppress:
		// 287 = MCIERR_DEVICE_NOT_READY (device not open)
		// 263 = MCIERR_INVALID_DEVICE_NAME (device alias not found)
		if (aError == 287 || aError == 263)
		{
			// Device not open or not found - this is expected when stopping/closing devices that were never opened
			// Don't log these errors to avoid spam
			return;
		}
		
		// Log other errors (unexpected ones that indicate real problems)
		char aErrorBuf[256];
		if (mciGetErrorStringA(aError, aErrorBuf, sizeof(aErrorBuf)))
		{
			char aDebugMsg[512];
			sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI Error: %s for command: %s\n", aErrorBuf, theCommand.c_str());
			OutputDebugStringA(aDebugMsg);
		}
	}
}

bool MCIMusicInterface::LoadMusic(int theSongId, const std::string& theFileName)
{
	// Check if already loaded
	if (mMusicMap.find(theSongId) != mMusicMap.end())
	{
		UnloadMusic(theSongId);
	}

	// Get the actual file path - MCI needs a real file path, not PAK paths
	// Try multiple path resolution methods
	char aFullPath[MAX_PATH];
	
	// First, try GetFullPath (from Sexy namespace)
	std::string aFullPathStr = Sexy::GetFullPath(theFileName);
	
	// Convert to absolute path for MCI (normalize the path)
	DWORD aPathLen = GetFullPathNameA(aFullPathStr.c_str(), MAX_PATH, aFullPath, NULL);
	if (aPathLen == 0 || aPathLen >= MAX_PATH)
	{
		// Fallback: try with current directory
		char aCurDir[MAX_PATH];
		GetCurrentDirectoryA(MAX_PATH, aCurDir);
		// Normalize the input path first
		std::string aNormalizedPath = theFileName;
		for (size_t i = 0; i < aNormalizedPath.length(); i++)
		{
			if (aNormalizedPath[i] == '/')
				aNormalizedPath[i] = '\\';
		}
		sprintf_s(aFullPath, sizeof(aFullPath), "%s\\%s", aCurDir, aNormalizedPath.c_str());
	}
	
	// Normalize path separators
	for (int i = 0; aFullPath[i] != '\0'; i++)
	{
		if (aFullPath[i] == '/')
			aFullPath[i] = '\\';
	}
	
	// Check if file exists as a real file (not in PAK)
	// MCI can't play from PAK files, so we need the actual file
	if (!PathFileExistsA(aFullPath))
	{
		// Try with .mp3 extension if not present
		std::string aTestPath = aFullPath;
		if (aTestPath.find_last_of('.') == std::string::npos)
		{
			aTestPath += ".mp3";
			if (PathFileExistsA(aTestPath.c_str()))
			{
				strncpy_s(aFullPath, aTestPath.c_str(), MAX_PATH - 1);
				aFullPath[MAX_PATH - 1] = '\0';
			}
		}
		
		// If still not found, try relative to current directory
		if (!PathFileExistsA(aFullPath))
		{
			char aCurDir[MAX_PATH];
			GetCurrentDirectoryA(MAX_PATH, aCurDir);
			sprintf_s(aFullPath, sizeof(aFullPath), "%s\\%s", aCurDir, theFileName.c_str());
		}
		
		// If still not found, return false - file must exist as a real file for MCI
		if (!PathFileExistsA(aFullPath))
		{
			char aDebugMsg[512];
			sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: File not found: %s (tried: %s)\n", theFileName.c_str(), aFullPath);
			OutputDebugStringA(aDebugMsg);
			return false;
		}
	}
	
	char aDebugMsg[512];
	sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Loading music file: %s\n", aFullPath);
	OutputDebugStringA(aDebugMsg);

	MCIMusicInfo aMusicInfo;
	aMusicInfo.mFileName = std::string(aFullPath);
	aMusicInfo.mAlias = GetAliasForSong(theSongId);
	
	mMusicMap.insert(MCIMusicMap::value_type(theSongId, aMusicInfo));
	
	return true;
}

void MCIMusicInterface::PlayMusic(int theSongId, int theOffset, bool noLoop)
{
	// Declare all variables at the start of the function to avoid redefinition
	char aStatusCmd[128];
	char aStatusResult[256];
	MCIERROR aStatusError;
	char aDebugMsg[512];
	
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
	{
		sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Song ID %d not loaded\n", theSongId);
		OutputDebugStringA(aDebugMsg);
		return;
	}

	MCIMusicInfo* aMusicInfo = &anItr->second;
	
	sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Playing song ID %d: %s (offset: %d, loop: %s)\n", 
		theSongId, aMusicInfo->mFileName.c_str(), theOffset, noLoop ? "no" : "yes");
	OutputDebugStringA(aDebugMsg);
	
	// Close device if it's open (use our tracking flag for efficiency)
	if (aMusicInfo->mIsOpen)
	{
		SendMCICommand("close " + aMusicInfo->mAlias);
		aMusicInfo->mIsOpen = false;
	}
	
	// Determine file type from extension
	std::string aExt = "";
	int aDotPos = aMusicInfo->mFileName.find_last_of('.');
	if (aDotPos != std::string::npos)
	{
		aExt = aMusicInfo->mFileName.substr(aDotPos + 1);
		// Convert to lowercase
		for (size_t i = 0; i < aExt.length(); i++)
			aExt[i] = tolower(aExt[i]);
	}
	
	// MCI can handle WAV, MP3, and some other formats
	// For MOD/OGG files, we'll skip them (they need special codecs)
	if (aExt == "mo3" || aExt == "mod")
	{
		// MOD files aren't directly supported by MCI without codecs
		aMusicInfo->mIsPlaying = false;
		return;
	}
	
	// Open the file - MCI needs proper device type for MP3
	// Use proper path escaping for Windows paths with spaces
	std::string aEscapedPath = aMusicInfo->mFileName;
	
	// Try to open the file and check if it succeeded
	std::string aOpenCmd;
	MCIERROR aOpenError = 0;
	
	if (aExt == "mp3")
	{
		// Try mpegvideo first (most common for MP3 on Windows)
		aOpenCmd = "open \"" + aEscapedPath + "\" type mpegvideo alias " + aMusicInfo->mAlias;
		char aOpenResult[256];
		aOpenError = mciSendStringA(aOpenCmd.c_str(), aOpenResult, sizeof(aOpenResult), NULL);
		if (aOpenError != 0)
		{
			// Try mpegvideoaudio
			aOpenCmd = "open \"" + aEscapedPath + "\" type mpegvideoaudio alias " + aMusicInfo->mAlias;
			aOpenError = mciSendStringA(aOpenCmd.c_str(), aOpenResult, sizeof(aOpenResult), NULL);
		}
		if (aOpenError != 0)
		{
			// Try sequencer (sometimes works for MP3)
			aOpenCmd = "open \"" + aEscapedPath + "\" type sequencer alias " + aMusicInfo->mAlias;
			aOpenError = mciSendStringA(aOpenCmd.c_str(), aOpenResult, sizeof(aOpenResult), NULL);
		}
		if (aOpenError != 0)
		{
			// Try without specifying type - let MCI auto-detect
			aOpenCmd = "open \"" + aEscapedPath + "\" alias " + aMusicInfo->mAlias;
			aOpenError = mciSendStringA(aOpenCmd.c_str(), aOpenResult, sizeof(aOpenResult), NULL);
		}
	}
	else if (aExt == "wav")
	{
		// For WAV, use waveaudio
		aOpenCmd = "open \"" + aEscapedPath + "\" type waveaudio alias " + aMusicInfo->mAlias;
		char aOpenResult[256];
		aOpenError = mciSendStringA(aOpenCmd.c_str(), aOpenResult, sizeof(aOpenResult), NULL);
	}
	else
	{
		// Let MCI auto-detect
		aOpenCmd = "open \"" + aEscapedPath + "\" alias " + aMusicInfo->mAlias;
		char aOpenResult[256];
		aOpenError = mciSendStringA(aOpenCmd.c_str(), aOpenResult, sizeof(aOpenResult), NULL);
	}
	
	// If open failed, log error and return
	if (aOpenError != 0)
	{
		char aErrorBuf[256];
		if (mciGetErrorStringA(aOpenError, aErrorBuf, sizeof(aErrorBuf)))
		{
			sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Failed to open file: %s (Error: %s, Command: %s)\n", 
				aMusicInfo->mFileName.c_str(), aErrorBuf, aOpenCmd.c_str());
			OutputDebugStringA(aDebugMsg);
		}
		aMusicInfo->mIsPlaying = false;
		aMusicInfo->mIsOpen = false;
		return;
	}
	
	sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Successfully opened file: %s\n", aMusicInfo->mFileName.c_str());
	OutputDebugStringA(aDebugMsg);
	
	// Device successfully opened
	aMusicInfo->mIsOpen = true;
	
	// Set volume (MCI volume is 0-1000, where 1000 = 100%)
	// Ensure volume is initialized to full if not set
	if (aMusicInfo->mVolume == 0.0 && mGlobalVolume > 0.0)
		aMusicInfo->mVolume = 1.0;
	
	int aVolume = (int)(aMusicInfo->mVolume * mGlobalVolume * 1000);
	aVolume = max(0, min(1000, aVolume));
	char aVolCmd[256];
	sprintf_s(aVolCmd, sizeof(aVolCmd), "setaudio %s volume to %d", aMusicInfo->mAlias.c_str(), aVolume);
	SendMCICommand(aVolCmd);
	
	// Play - MCI needs the file to be opened first, then we play it
	std::string aPlayCmd = "play " + aMusicInfo->mAlias;
	if (!noLoop)
		aPlayCmd += " repeat";
	
	if (theOffset > 0)
	{
		char aOffsetStr[64];
		sprintf_s(aOffsetStr, sizeof(aOffsetStr), " from %d", theOffset);
		aPlayCmd += aOffsetStr;
	}
	
	// Send play command and check for errors directly (don't use SendMCICommand which suppresses errors)
	char aPlayResult[256];
	MCIERROR aPlayError = mciSendStringA(aPlayCmd.c_str(), aPlayResult, sizeof(aPlayResult), NULL);
	if (aPlayError != 0)
	{
		char aErrorBuf[256];
		if (mciGetErrorStringA(aPlayError, aErrorBuf, sizeof(aErrorBuf)))
		{
			sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Failed to play: %s (Error: %s, Command: %s)\n", 
				aMusicInfo->mFileName.c_str(), aErrorBuf, aPlayCmd.c_str());
			OutputDebugStringA(aDebugMsg);
		}
		aMusicInfo->mIsPlaying = false;
		aMusicInfo->mIsPaused = false;
		return;
	}
	
	sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Play command sent successfully: %s\n", aPlayCmd.c_str());
	OutputDebugStringA(aDebugMsg);
	
	// Wait a tiny bit for playback to start, then check status
	Sleep(50);
	
	// Check if it's actually playing (reuse variables from earlier)
	sprintf_s(aStatusCmd, sizeof(aStatusCmd), "status %s mode", aMusicInfo->mAlias.c_str());
	aStatusError = mciSendStringA(aStatusCmd, aStatusResult, sizeof(aStatusResult), NULL);
	
	if (aStatusError == 0)
	{
		std::string aStatus = aStatusResult;
		// Convert to lowercase for comparison
		for (size_t i = 0; i < aStatus.length(); i++)
			aStatus[i] = tolower(aStatus[i]);
		
		sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Play status: %s\n", aStatus.c_str());
		OutputDebugStringA(aDebugMsg);
		
		if (aStatus.find("playing") != std::string::npos)
		{
			aMusicInfo->mIsPlaying = true;
			aMusicInfo->mIsPaused = false;
			sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Successfully started playing: %s\n", aMusicInfo->mFileName.c_str());
			OutputDebugStringA(aDebugMsg);
		}
		else
		{
			aMusicInfo->mIsPlaying = false;
			sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Not playing (status: %s): %s\n", aStatus.c_str(), aMusicInfo->mFileName.c_str());
			OutputDebugStringA(aDebugMsg);
		}
	}
	else
	{
		aMusicInfo->mIsPlaying = false;
		char aErrorBuf[256];
		if (mciGetErrorStringA(aStatusError, aErrorBuf, sizeof(aErrorBuf)))
		{
			sprintf_s(aDebugMsg, sizeof(aDebugMsg), "MCI: Failed to get status: %s (Error: %s)\n", 
				aMusicInfo->mFileName.c_str(), aErrorBuf);
			OutputDebugStringA(aDebugMsg);
		}
	}
	
	aMusicInfo->mIsPaused = false;
}

void MCIMusicInterface::StopMusic(int theSongId)
{
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	
	// Only stop/close if the device is actually open (use our tracking flag)
	if (aMusicInfo->mIsOpen)
	{
		SendMCICommand("stop " + aMusicInfo->mAlias);
		SendMCICommand("close " + aMusicInfo->mAlias);
		aMusicInfo->mIsOpen = false;
	}
	
	aMusicInfo->mVolume = 0.0;
	aMusicInfo->mIsPlaying = false;
	aMusicInfo->mIsPaused = false;
}

void MCIMusicInterface::StopAllMusic()
{
	MCIMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		MCIMusicInfo* aMusicInfo = &anItr->second;
		aMusicInfo->mVolume = 0.0;
		aMusicInfo->mIsPlaying = false;
		aMusicInfo->mIsPaused = false;
		
		SendMCICommand("stop " + aMusicInfo->mAlias);
		SendMCICommand("close " + aMusicInfo->mAlias);
		++anItr;
	}
}

void MCIMusicInterface::UnloadMusic(int theSongId)
{
	StopMusic(theSongId);
	
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr != mMusicMap.end())
	{
		mMusicMap.erase(anItr);
	}
}

void MCIMusicInterface::UnloadAllMusic()
{
	StopAllMusic();
	mMusicMap.clear();
}

void MCIMusicInterface::PauseMusic(int theSongId)
{
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	
	// Only pause if device is open and playing
	if (aMusicInfo->mIsOpen && aMusicInfo->mIsPlaying && !aMusicInfo->mIsPaused)
	{
		SendMCICommand("pause " + aMusicInfo->mAlias);
		aMusicInfo->mIsPaused = true;
	}
}

void MCIMusicInterface::PauseAllMusic()
{
	MCIMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		MCIMusicInfo* aMusicInfo = &anItr->second;
		
		// Only pause if device is open and playing
		if (aMusicInfo->mIsOpen && aMusicInfo->mIsPlaying && !aMusicInfo->mIsPaused)
		{
			SendMCICommand("pause " + aMusicInfo->mAlias);
			aMusicInfo->mIsPaused = true;
		}
		++anItr;
	}
}

void MCIMusicInterface::ResumeAllMusic()
{
	MCIMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		MCIMusicInfo* aMusicInfo = &anItr->second;
		
		// Only resume if device is open and paused
		if (aMusicInfo->mIsOpen && aMusicInfo->mIsPaused)
		{
			SendMCICommand("resume " + aMusicInfo->mAlias);
			aMusicInfo->mIsPaused = false;
		}
		++anItr;
	}
}

void MCIMusicInterface::ResumeMusic(int theSongId)
{
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	
	// Only resume if device is open and paused
	if (aMusicInfo->mIsOpen && aMusicInfo->mIsPaused)
	{
		SendMCICommand("resume " + aMusicInfo->mAlias);
		aMusicInfo->mIsPaused = false;
	}
}

void MCIMusicInterface::FadeIn(int theSongId, int theOffset, double theSpeed, bool noLoop)
{
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	aMusicInfo->mVolumeAdd = theSpeed;
	aMusicInfo->mStopOnFade = noLoop;
	aMusicInfo->mVolume = 0.0;
	
	PlayMusic(theSongId, theOffset, noLoop);
}

void MCIMusicInterface::FadeOut(int theSongId, bool stopSong, double theSpeed)
{
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	if (aMusicInfo->mVolume != 0.0)
	{
		aMusicInfo->mVolumeAdd = -theSpeed;
	}
	aMusicInfo->mStopOnFade = stopSong;
}

void MCIMusicInterface::FadeOutAll(bool stopSong, double theSpeed)
{
	MCIMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		MCIMusicInfo* aMusicInfo = &anItr->second;
		aMusicInfo->mVolumeAdd = -theSpeed;
		aMusicInfo->mStopOnFade = stopSong;
		++anItr;
	}
}

void MCIMusicInterface::SetVolume(double theVolume)
{
	mGlobalVolume = theVolume;
	
	// Update all playing songs
	MCIMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		MCIMusicInfo* aMusicInfo = &anItr->second;
		if (aMusicInfo->mIsPlaying)
		{
			int aVolume = (int)(aMusicInfo->mVolume * mGlobalVolume * 1000);
			aVolume = max(0, min(1000, aVolume));
			char aVolCmd[256];
			sprintf_s(aVolCmd, sizeof(aVolCmd), "setaudio %s volume to %d", aMusicInfo->mAlias.c_str(), aVolume);
			SendMCICommand(aVolCmd);
		}
		++anItr;
	}
}

void MCIMusicInterface::SetSongVolume(int theSongId, double theVolume)
{
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	aMusicInfo->mVolume = theVolume;
	
	// Always update volume if the file is open (check if alias exists)
	char aStatusCmd[128];
	sprintf_s(aStatusCmd, sizeof(aStatusCmd), "status %s ready", aMusicInfo->mAlias.c_str());
	char aStatusResult[256];
	MCIERROR aStatusError = mciSendStringA(aStatusCmd, aStatusResult, sizeof(aStatusResult), NULL);
	
	if (aStatusError == 0)
	{
		int aVolume = (int)(aMusicInfo->mVolume * mGlobalVolume * 1000);
		aVolume = max(0, min(1000, aVolume));
		char aVolCmd[256];
		sprintf_s(aVolCmd, sizeof(aVolCmd), "setaudio %s volume to %d", aMusicInfo->mAlias.c_str(), aVolume);
		SendMCICommand(aVolCmd);
	}
}

void MCIMusicInterface::SetSongMaxVolume(int theSongId, double theMaxVolume)
{
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	aMusicInfo->mVolumeCap = theMaxVolume;
	aMusicInfo->mVolume = min(aMusicInfo->mVolume, theMaxVolume);
	
	// Always update volume if the file is open
	char aStatusCmd[128];
	sprintf_s(aStatusCmd, sizeof(aStatusCmd), "status %s ready", aMusicInfo->mAlias.c_str());
	char aStatusResult[256];
	MCIERROR aStatusError = mciSendStringA(aStatusCmd, aStatusResult, sizeof(aStatusResult), NULL);
	
	if (aStatusError == 0)
	{
		int aVolume = (int)(aMusicInfo->mVolume * mGlobalVolume * 1000);
		aVolume = max(0, min(1000, aVolume));
		char aVolCmd[256];
		sprintf_s(aVolCmd, sizeof(aVolCmd), "setaudio %s volume to %d", aMusicInfo->mAlias.c_str(), aVolume);
		SendMCICommand(aVolCmd);
	}
}

bool MCIMusicInterface::IsPlaying(int theSongId)
{
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return false;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	return aMusicInfo->mIsPlaying && !aMusicInfo->mIsPaused;
}

void MCIMusicInterface::SetMusicAmplify(int theSongId, double theAmp)
{
	// MCI doesn't have a direct amplify function, so we adjust volume instead
	MCIMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	MCIMusicInfo* aMusicInfo = &anItr->second;
	// Amplify is typically 0.5, so we can adjust volume cap
	aMusicInfo->mVolumeCap = min(1.0, aMusicInfo->mVolumeCap * theAmp * 2.0);
}

void MCIMusicInterface::Update()
{
	MCIMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		MCIMusicInfo* aMusicInfo = &anItr->second;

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

			// Update volume if the file is open
			char aStatusCmd[128];
			sprintf_s(aStatusCmd, sizeof(aStatusCmd), "status %s ready", aMusicInfo->mAlias.c_str());
			char aStatusResult[256];
			MCIERROR aStatusError = mciSendStringA(aStatusCmd, aStatusResult, sizeof(aStatusResult), NULL);
			
			if (aStatusError == 0)
			{
				int aVolume = (int)(aMusicInfo->mVolume * mGlobalVolume * 1000);
				aVolume = max(0, min(1000, aVolume));
				char aVolCmd[256];
				sprintf_s(aVolCmd, sizeof(aVolCmd), "setaudio %s volume to %d", aMusicInfo->mAlias.c_str(), aVolume);
				SendMCICommand(aVolCmd);
			}
		}

		++anItr;
	}	
}

