#include "WMFMusicInterface.h"
#include "../PakLib/PakInterface.h"
#include "Common.h"
#include <windows.h>
#include <oleauto.h>
#include <propidl.h>
#include <oaidl.h>
#include <ocidl.h>
#include <propvarutil.h>
#include <shlwapi.h>
#include <algorithm>
#include <cctype>

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "propsys.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

using namespace Sexy;

WMFMusicInfo::WMFMusicInfo()
{
	mMediaSession = NULL;
	mTopology = NULL;
	mMediaSource = NULL;
	mVolumeControl = NULL;
	mVolume = 1.0;
	mVolumeAdd = 0.0;
	mVolumeCap = 1.0;
	mStopOnFade = false;
	mIsPlaying = false;
	mIsPaused = false;
	mIsLoaded = false;
	mTopologyReady = false;
}

WMFMusicInfo::~WMFMusicInfo()
{
	if (mMediaSession)
	{
		mMediaSession->Shutdown();
		mMediaSession->Release();
		mMediaSession = NULL;
	}
	if (mTopology)
	{
		mTopology->Release();
		mTopology = NULL;
	}
	if (mMediaSource)
	{
		mMediaSource->Shutdown();
		mMediaSource->Release();
		mMediaSource = NULL;
	}
	if (mVolumeControl)
	{
		mVolumeControl->Release();
		mVolumeControl = NULL;
	}
}

WMFMusicInterface::WMFMusicInterface(HWND theHWnd)
{
	mMaxMusicVolume = 100;
	mGlobalVolume = 1.0;
	mIsInitialized = false;
	InitializeWMF();
}

WMFMusicInterface::~WMFMusicInterface()
{
	StopAllMusic();
	UnloadAllMusic();
	ShutdownWMF();
}

void WMFMusicInterface::InitializeWMF()
{
	// Initialize COM
	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE)
	{
		// Initialize Media Foundation
		hr = MFStartup(MF_VERSION);
		if (SUCCEEDED(hr))
		{
			mIsInitialized = true;
		}
	}
}

void WMFMusicInterface::ShutdownWMF()
{
	if (mIsInitialized)
	{
		MFShutdown();
		CoUninitialize();
		mIsInitialized = false;
	}
}

std::string WMFMusicInterface::GetFullPath(const std::string& theFileName)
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

bool WMFMusicInterface::LoadMusic(int theSongId, const std::string& theFileName)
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
	
	// Create music info - we'll create the source reader when playing
	WMFMusicInfo* aMusicInfo = new WMFMusicInfo();
	aMusicInfo->mFileName = aFullPath;
	aMusicInfo->mIsLoaded = true;

	mMusicMap[theSongId] = aMusicInfo;

	return true;
}

void WMFMusicInterface::CreateTopology(WMFMusicInfo* theMusicInfo)
{
	if (!theMusicInfo)
		return;

	// Release old topology if exists
	if (theMusicInfo->mTopology)
	{
		theMusicInfo->mTopology->Release();
		theMusicInfo->mTopology = NULL;
	}
	if (theMusicInfo->mMediaSession)
	{
		theMusicInfo->mMediaSession->Shutdown();
		theMusicInfo->mMediaSession->Release();
		theMusicInfo->mMediaSession = NULL;
	}

	// Create media session
	HRESULT hr = MFCreateMediaSession(NULL, &theMusicInfo->mMediaSession);
	if (FAILED(hr))
		return;

	// Create topology
	hr = MFCreateTopology(&theMusicInfo->mTopology);
	if (FAILED(hr))
		return;

	// Create media source directly from URL
	std::string aFullPath = theMusicInfo->mFileName;
	
	// Convert to file:// URL format for WMF
	std::string aFileURL = "file:///";
	// Replace backslashes with forward slashes and escape special characters
	for (size_t i = 0; i < aFullPath.length(); i++)
	{
		if (aFullPath[i] == '\\')
			aFileURL += '/';
		else if (aFullPath[i] == ' ')
			aFileURL += "%20";
		else if (aFullPath[i] == ':')
			aFileURL += ':';
		else
			aFileURL += aFullPath[i];
	}
	
	int aSizeNeeded = MultiByteToWideChar(CP_UTF8, 0, aFileURL.c_str(), -1, NULL, 0);
	if (aSizeNeeded <= 0)
		return;

	wchar_t* aWidePath = new wchar_t[aSizeNeeded];
	MultiByteToWideChar(CP_UTF8, 0, aFileURL.c_str(), -1, aWidePath, aSizeNeeded);
	
	IMFSourceResolver* aSourceResolver = NULL;
	hr = MFCreateSourceResolver(&aSourceResolver);
	if (FAILED(hr))
	{
		delete[] aWidePath;
		return;
	}

	MF_OBJECT_TYPE aObjectType = MF_OBJECT_INVALID;
	IUnknown* aSourceUnk = NULL;
	hr = aSourceResolver->CreateObjectFromURL(aWidePath, MF_RESOLUTION_MEDIASOURCE, NULL, &aObjectType, &aSourceUnk);
	aSourceResolver->Release();
	delete[] aWidePath;

	if (FAILED(hr) || !aSourceUnk)
		return;

	IMFMediaSource* aMediaSource = NULL;
	hr = aSourceUnk->QueryInterface(__uuidof(IMFMediaSource), (LPVOID*)&aMediaSource);
	aSourceUnk->Release();

	if (FAILED(hr))
		return;

	IMFPresentationDescriptor* aPD = NULL;
	hr = aMediaSource->CreatePresentationDescriptor(&aPD);
	if (FAILED(hr))
	{
		aMediaSource->Release();
		return;
	}

	// Create source node
	IMFTopologyNode* aSourceNode = NULL;
	hr = MFCreateTopologyNode(MF_TOPOLOGY_SOURCESTREAM_NODE, &aSourceNode);
	if (SUCCEEDED(hr))
	{
		hr = aSourceNode->SetUnknown(MF_TOPONODE_SOURCE, aMediaSource);
		if (SUCCEEDED(hr))
		{
			hr = aSourceNode->SetUnknown(MF_TOPONODE_PRESENTATION_DESCRIPTOR, aPD);
		}
		if (SUCCEEDED(hr))
		{
			hr = theMusicInfo->mTopology->AddNode(aSourceNode);
		}
		if (SUCCEEDED(hr))
		{
			// Create output node
			IMFTopologyNode* aOutputNode = NULL;
			hr = MFCreateTopologyNode(MF_TOPOLOGY_OUTPUT_NODE, &aOutputNode);
			if (SUCCEEDED(hr))
			{
				IMFActivate* aSinkActivate = NULL;
				hr = MFCreateAudioRendererActivate(&aSinkActivate);
				if (SUCCEEDED(hr))
				{
					hr = aOutputNode->SetObject(aSinkActivate);
					if (SUCCEEDED(hr))
					{
						hr = theMusicInfo->mTopology->AddNode(aOutputNode);
					}
					if (SUCCEEDED(hr))
					{
						hr = aSourceNode->ConnectOutput(0, aOutputNode, 0);
					}
					aSinkActivate->Release();
				}
				aOutputNode->Release();
			}
		}
		if (aSourceNode)
			aSourceNode->Release();
	}

	if (aPD)
		aPD->Release();

	// Keep reference to media source
	if (SUCCEEDED(hr) && aMediaSource)
	{
		// Release old media source if exists
		if (theMusicInfo->mMediaSource)
		{
			theMusicInfo->mMediaSource->Shutdown();
			theMusicInfo->mMediaSource->Release();
		}
		
		theMusicInfo->mMediaSource = aMediaSource;
		// Don't AddRef - we already have a reference from QueryInterface
		
		// Set topology on session
		IMFMediaSession* aSession = theMusicInfo->mMediaSession;
		if (aSession && theMusicInfo->mTopology)
		{
			hr = aSession->SetTopology(0, theMusicInfo->mTopology);
			theMusicInfo->mTopologyReady = false; // Will be set to true when MESessionTopologySet event is received
		}
	}
	else
	{
		if (aMediaSource)
		{
			aMediaSource->Shutdown();
			aMediaSource->Release();
		}
	}
}

void WMFMusicInterface::PlayMusic(int theSongId, int theOffset, bool noLoop)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	if (!aMusicInfo || !aMusicInfo->mIsLoaded)
		return;

	// Stop current playback
	StopMusic(theSongId);

	// Create topology
	CreateTopology(aMusicInfo);
	if (!aMusicInfo->mMediaSession)
		return;

	// Mark as playing - will actually start when topology is ready
	aMusicInfo->mIsPlaying = true;
	aMusicInfo->mIsPaused = false;
	
	// If topology is already ready, start immediately
	if (aMusicInfo->mTopologyReady)
	{
		PROPVARIANT aVarStart;
		PropVariantInit(&aVarStart);
		aVarStart.vt = VT_EMPTY;
		HRESULT hr = aMusicInfo->mMediaSession->Start(NULL, &aVarStart);
		PropVariantClear(&aVarStart);
		if (FAILED(hr))
		{
			aMusicInfo->mIsPlaying = false;
		}
		else
		{
			GetVolumeControl(aMusicInfo);
			SetSongVolume(theSongId, aMusicInfo->mVolume);
		}
	}
}

void WMFMusicInterface::StopMusic(int theSongId)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	if (!aMusicInfo || !aMusicInfo->mMediaSession)
		return;

	if (aMusicInfo->mIsPlaying)
	{
		aMusicInfo->mMediaSession->Stop();
		aMusicInfo->mIsPlaying = false;
		aMusicInfo->mIsPaused = false;
	}
}

void WMFMusicInterface::StopAllMusic()
{
	WMFMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		WMFMusicInfo* aMusicInfo = anItr->second;
		if (aMusicInfo && aMusicInfo->mMediaSession && aMusicInfo->mIsPlaying)
		{
			aMusicInfo->mMediaSession->Stop();
			aMusicInfo->mIsPlaying = false;
			aMusicInfo->mIsPaused = false;
		}
		++anItr;
	}
}

void WMFMusicInterface::UnloadMusic(int theSongId)
{
	StopMusic(theSongId);

	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr != mMusicMap.end())
	{
		delete anItr->second;
		mMusicMap.erase(anItr);
	}
}

void WMFMusicInterface::UnloadAllMusic()
{
	StopAllMusic();
	
	WMFMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		delete anItr->second;
		++anItr;
	}
	mMusicMap.clear();
}

void WMFMusicInterface::PauseMusic(int theSongId)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	if (!aMusicInfo || !aMusicInfo->mMediaSession || !aMusicInfo->mIsPlaying || aMusicInfo->mIsPaused)
		return;

	aMusicInfo->mMediaSession->Pause();
	aMusicInfo->mIsPaused = true;
}

void WMFMusicInterface::PauseAllMusic()
{
	WMFMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		WMFMusicInfo* aMusicInfo = anItr->second;
		if (aMusicInfo && aMusicInfo->mMediaSession && aMusicInfo->mIsPlaying && !aMusicInfo->mIsPaused)
		{
			aMusicInfo->mMediaSession->Pause();
			aMusicInfo->mIsPaused = true;
		}
		++anItr;
	}
}

void WMFMusicInterface::ResumeAllMusic()
{
	WMFMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		WMFMusicInfo* aMusicInfo = anItr->second;
		if (aMusicInfo && aMusicInfo->mMediaSession && aMusicInfo->mIsPaused)
		{
			PROPVARIANT aVarStart;
			PropVariantInit(&aVarStart);
			aVarStart.vt = VT_EMPTY;
			aMusicInfo->mMediaSession->Start(NULL, &aVarStart);
			PropVariantClear(&aVarStart);
			aMusicInfo->mIsPaused = false;
		}
		++anItr;
	}
}

void WMFMusicInterface::ResumeMusic(int theSongId)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	if (!aMusicInfo || !aMusicInfo->mMediaSession || !aMusicInfo->mIsPaused)
		return;

	PROPVARIANT aVarStart;
	PropVariantInit(&aVarStart);
	aVarStart.vt = VT_EMPTY;
	aMusicInfo->mMediaSession->Start(NULL, &aVarStart);
	PropVariantClear(&aVarStart);
	aMusicInfo->mIsPaused = false;
}

void WMFMusicInterface::FadeIn(int theSongId, int theOffset, double theSpeed, bool noLoop)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	aMusicInfo->mVolumeAdd = theSpeed;
	aMusicInfo->mStopOnFade = noLoop;
	aMusicInfo->mVolume = 0.0;

	PlayMusic(theSongId, theOffset, noLoop);
}

void WMFMusicInterface::FadeOut(int theSongId, bool stopSong, double theSpeed)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	if (aMusicInfo->mIsPlaying && aMusicInfo->mVolume != 0.0)
	{
		aMusicInfo->mVolumeAdd = -theSpeed;
	}
	aMusicInfo->mStopOnFade = stopSong;
}

void WMFMusicInterface::FadeOutAll(bool stopSong, double theSpeed)
{
	WMFMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		WMFMusicInfo* aMusicInfo = anItr->second;
		if (aMusicInfo->mIsPlaying)
		{
			aMusicInfo->mVolumeAdd = -theSpeed;
		}
		aMusicInfo->mStopOnFade = stopSong;
		++anItr;
	}
}

void WMFMusicInterface::SetSongVolume(int theSongId, double theVolume)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	aMusicInfo->mVolume = theVolume;

	// Set volume on media player
	if (aMusicInfo->mVolumeControl)
	{
		float aFinalVolume = (float)(aMusicInfo->mVolume * mGlobalVolume);
		aFinalVolume = max(0.0f, min(1.0f, aFinalVolume));
		aMusicInfo->mVolumeControl->SetMasterVolume(aFinalVolume);
	}
}

void WMFMusicInterface::SetSongMaxVolume(int theSongId, double theMaxVolume)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	aMusicInfo->mVolumeCap = theMaxVolume;
	aMusicInfo->mVolume = min(aMusicInfo->mVolume, theMaxVolume);

	SetSongVolume(theSongId, aMusicInfo->mVolume);
}

bool WMFMusicInterface::IsPlaying(int theSongId)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return false;

	WMFMusicInfo* aMusicInfo = anItr->second;
	return aMusicInfo && aMusicInfo->mIsPlaying && !aMusicInfo->mIsPaused;
}

void WMFMusicInterface::SetVolume(double theVolume)
{
	mGlobalVolume = theVolume;

	WMFMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		SetSongVolume(anItr->first, anItr->second->mVolume);
		++anItr;
	}
}

void WMFMusicInterface::SetMusicAmplify(int theSongId, double theAmp)
{
	WMFMusicMap::iterator anItr = mMusicMap.find(theSongId);
	if (anItr == mMusicMap.end())
		return;

	WMFMusicInfo* aMusicInfo = anItr->second;
	aMusicInfo->mVolumeCap = min(1.0, aMusicInfo->mVolumeCap * theAmp * 2.0);
	SetSongVolume(theSongId, aMusicInfo->mVolume);
}

void WMFMusicInterface::Update()
{
	WMFMusicMap::iterator anItr = mMusicMap.begin();
	while (anItr != mMusicMap.end())
	{
		WMFMusicInfo* aMusicInfo = anItr->second;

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

		// Handle media session events
		if (aMusicInfo->mMediaSession)
		{
			HandleMediaSessionEvent(aMusicInfo);
		}

		++anItr;
	}
}

void WMFMusicInterface::GetVolumeControl(WMFMusicInfo* theMusicInfo)
{
	if (!theMusicInfo || !theMusicInfo->mMediaSession || theMusicInfo->mVolumeControl)
		return;

	// Get volume control from audio renderer service
	// MR_AUDIO_RENDERER_SERVICE is defined as {0xE0F9E8E3, 0x9F8C, 0x4566, {0x8C, 0x5C, 0x99, 0x40, 0x0F, 0x93, 0x25, 0x27}}
	static const GUID MR_AUDIO_RENDERER_SERVICE_GUID = {0xE0F9E8E3, 0x9F8C, 0x4566, {0x8C, 0x5C, 0x99, 0x40, 0x0F, 0x93, 0x25, 0x27}};
	
	IMFGetService* aGetService = NULL;
	HRESULT hr = theMusicInfo->mMediaSession->QueryInterface(__uuidof(IMFGetService), (LPVOID*)&aGetService);
	if (SUCCEEDED(hr))
	{
		hr = aGetService->GetService(MR_AUDIO_RENDERER_SERVICE_GUID, __uuidof(IMFSimpleAudioVolume), (LPVOID*)&theMusicInfo->mVolumeControl);
		aGetService->Release();
	}
}

void WMFMusicInterface::HandleMediaSessionEvent(WMFMusicInfo* theMusicInfo)
{
	if (!theMusicInfo || !theMusicInfo->mMediaSession)
		return;
		
	IMFMediaEvent* aEvent = NULL;
	HRESULT hr = theMusicInfo->mMediaSession->GetEvent(0, &aEvent);

	while (SUCCEEDED(hr) && aEvent)
	{
		MediaEventType aEventType;
		hr = aEvent->GetType(&aEventType);

		if (SUCCEEDED(hr))
		{
			if (aEventType == MESessionTopologySet)
			{
				// Topology is now ready, get volume control and start playback if needed
				theMusicInfo->mTopologyReady = true;
				GetVolumeControl(theMusicInfo);
				
				// If we were waiting to start, start now
				if (theMusicInfo->mIsPlaying && !theMusicInfo->mIsPaused)
				{
					PROPVARIANT aVarStart;
					PropVariantInit(&aVarStart);
					aVarStart.vt = VT_EMPTY;
					HRESULT startHr = theMusicInfo->mMediaSession->Start(NULL, &aVarStart);
					PropVariantClear(&aVarStart);
					if (FAILED(startHr))
					{
						theMusicInfo->mIsPlaying = false;
					}
				}
			}
			else if (aEventType == MESessionEnded)
			{
				theMusicInfo->mIsPlaying = false;
				theMusicInfo->mIsPaused = false;
			}
			else if (aEventType == MESessionTopologyStatus)
			{
				// Check topology status
				PROPVARIANT aVar;
				PropVariantInit(&aVar);
				if (SUCCEEDED(aEvent->GetValue(&aVar)) && aVar.vt == VT_UI4)
				{
					ULONG aStatus = aVar.ulVal;
					if (aStatus == MF_TOPOSTATUS_READY)
					{
						theMusicInfo->mTopologyReady = true;
					}
				}
				PropVariantClear(&aVar);
			}
		}

		aEvent->Release();
		aEvent = NULL;
		
		if (FAILED(hr))
			break;

		hr = theMusicInfo->mMediaSession->GetEvent(0, &aEvent);
	}
}

