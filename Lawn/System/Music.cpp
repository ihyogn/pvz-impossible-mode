#include "Music.h"
#include "../Board.h"
#include "PlayerInfo.h"
#include "../../LawnApp.h"
#include "../../PakLib/PakInterface.h"
#include "../../Sexy.TodLib/TodDebug.h"
#include "../../Sexy.TodLib/TodCommon.h"
#include "../../SexyAppFramework/MusicInterface.h"

using namespace Sexy;

Music::Music()
{
	mApp = (LawnApp*)gSexyAppBase;
	mMusicInterface = gSexyAppBase->mMusicInterface;
	mCurMusicTune = MusicTune::MUSIC_TUNE_NONE;
	mCurMusicFileMain = MusicFile::MUSIC_FILE_NONE;
	mCurMusicFileDrums = MusicFile::MUSIC_FILE_NONE;
	mCurMusicFileHihats = MusicFile::MUSIC_FILE_NONE;
	mBurstOverride = -1;
	mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_OFF;
	mQueuedDrumTrackPackedOrder = -1;
	mBaseBPM = 155;
	mBaseModSpeed = 3;
	mMusicBurstState = MusicBurstState::MUSIC_BURST_OFF;
	mPauseOffset = 0;
	mPauseOffsetDrums = 0;
	mPaused = false;
	mMusicDisabled = false;
	mFadeOutCounter = 0;
	mFadeOutDuration = 0;
}

MusicFileData gMusicFileData[MusicFile::NUM_MUSIC_FILES];  

bool Music::TodLoadMusic(MusicFile theMusicFile, const std::string& theFileName)
{
	// Use MusicInterface to load music - it will handle the file format
	return mMusicInterface->LoadMusic((int)theMusicFile, theFileName);
}

void Music::SetupMusicFileForTune(MusicFile theMusicFile, MusicTune theMusicTune)
{
	// MCI doesn't support MOD track mixing, so we just set volume
	// The music system will handle volume mixing through SetSongVolume
}

void Music::LoadSong(MusicFile theMusicFile, const std::string& theFileName)
{
	TodHesitationTrace("preloadsong");
	if (!TodLoadMusic(theMusicFile, theFileName))
	{
		TodTrace("music failed to load\n");
		mMusicDisabled = true;
	}
	else
	{
		TodHesitationTrace("song '%s'", theFileName.c_str());
	}
}

void Music::MusicTitleScreenInit()
{
	LoadSong(MusicFile::MUSIC_FILE_MAIN_MUSIC, "sounds\\main.mp3");
	MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_TITLE_CRAZY_DAVE_MAIN_THEME);
}

void Music::MusicInit()
{
#ifdef _DEBUG
	int aNumLoadingTasks = mApp->mCompletedLoadingThreadTasks + GetNumLoadingTasks();
#endif

	// Load all music files with new names
	LoadSong(MusicFile::MUSIC_FILE_MAIN_MUSIC, "sounds\\main.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	LoadSong(MusicFile::MUSIC_FILE_DAY, "sounds\\day.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	LoadSong(MusicFile::MUSIC_FILE_NIGHT, "sounds\\night.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	LoadSong(MusicFile::MUSIC_FILE_POOL, "sounds\\pool.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	LoadSong(MusicFile::MUSIC_FILE_FOG, "sounds\\fog.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	LoadSong(MusicFile::MUSIC_FILE_ROOF, "sounds\\roof.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	LoadSong(MusicFile::MUSIC_FILE_MINI, "sounds\\mini.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	LoadSong(MusicFile::MUSIC_FILE_BOSS, "sounds\\boss.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	LoadSong(MusicFile::MUSIC_FILE_ULTIMATE, "sounds\\ultimate.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;

#ifdef _DEBUG
	LoadSong(MusicFile::MUSIC_FILE_CREDITS_ZOMBIES_ON_YOUR_LAWN, "sounds\\ZombiesOnYourLawn.mp3");
	mApp->mCompletedLoadingThreadTasks += 500;
	if (mApp->mCompletedLoadingThreadTasks != aNumLoadingTasks)
		TodTrace("Didn't calculate loading task count correctly!!!!");
#endif
}

void Music::MusicCreditScreenInit()
{
#ifndef _DEBUG
	if (!mMusicInterface->IsPlaying((int)MusicFile::MUSIC_FILE_CREDITS_ZOMBIES_ON_YOUR_LAWN))
		LoadSong(MusicFile::MUSIC_FILE_CREDITS_ZOMBIES_ON_YOUR_LAWN, "sounds\\ZombiesOnYourLawn.mp3");
#endif
}

void Music::StopAllMusic()
{
	if (mMusicInterface != nullptr)
	{
		if (mCurMusicFileMain != MusicFile::MUSIC_FILE_NONE)
			mMusicInterface->StopMusic(mCurMusicFileMain);
		if (mCurMusicFileDrums != MusicFile::MUSIC_FILE_NONE)
			mMusicInterface->StopMusic(mCurMusicFileDrums);
		if (mCurMusicFileHihats != MusicFile::MUSIC_FILE_NONE)
			mMusicInterface->StopMusic(mCurMusicFileHihats);
	}

	mCurMusicTune = MusicTune::MUSIC_TUNE_NONE;
	mCurMusicFileMain = MusicFile::MUSIC_FILE_NONE;
	mCurMusicFileDrums = MusicFile::MUSIC_FILE_NONE;
	mCurMusicFileHihats = MusicFile::MUSIC_FILE_NONE;
	mQueuedDrumTrackPackedOrder = -1;
	mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_OFF;
	mMusicBurstState = MusicBurstState::MUSIC_BURST_OFF;
	mPauseOffset = 0;
	mPauseOffsetDrums = 0;
	mPaused = false;
	mFadeOutCounter = 0;
}

int Music::GetMusicHandle(MusicFile theMusicFile)
{
	// Just return the music file ID - MCI doesn't need handles like BASS did
	return (int)theMusicFile;
}

void Music::PlayFromOffset(MusicFile theMusicFile, int theOffset, double theVolume)
{
	if (mApp == nullptr) mApp = (LawnApp*)gSexyApp;
	
	bool aNoLoop = theMusicFile == MusicFile::MUSIC_FILE_CREDITS_ZOMBIES_ON_YOUR_LAWN;
	mMusicInterface->SetSongVolume((int)theMusicFile, theVolume);
	mMusicInterface->PlayMusic((int)theMusicFile, theOffset, aNoLoop);
}

void Music::PlayMusic(MusicTune theMusicTune, int theOffset, int theDrumsOffset)
{
	if (mMusicDisabled)
		return;

	mCurMusicTune = theMusicTune;
	mCurMusicFileMain = MusicFile::MUSIC_FILE_NONE;
	mCurMusicFileDrums = MusicFile::MUSIC_FILE_NONE;
	mCurMusicFileHihats = MusicFile::MUSIC_FILE_NONE;
	bool aRestartingSong = theOffset != -1;

	switch (theMusicTune)
	{
	case MusicTune::MUSIC_TUNE_DAY_GRASSWALK:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_DAY;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_NIGHT_MOONGRAINS:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_NIGHT;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_POOL_WATERYGRAVES:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_POOL;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_FOG_RIGORMORMIST:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_FOG;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_ROOF_GRAZETHEROOF:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_ROOF;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_CHOOSE_YOUR_SEEDS:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_MAIN_MUSIC;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_TITLE_CRAZY_DAVE_MAIN_THEME:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_MAIN_MUSIC;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_ZEN_GARDEN:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_MAIN_MUSIC;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_PUZZLE_CEREBRAWL:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_MAIN_MUSIC;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_MINIGAME_LOONBOON:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_MINI;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_CONVEYER:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_MINI;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_FINAL_BOSS_BRAINIAC_MANIAC:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_BOSS;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	case MusicTune::MUSIC_TUNE_CREDITS_ZOMBIES_ON_YOUR_LAWN:
		mCurMusicFileMain = MusicFile::MUSIC_FILE_CREDITS_ZOMBIES_ON_YOUR_LAWN;
		if (theOffset == -1)
			theOffset = 0;
		PlayFromOffset(mCurMusicFileMain, theOffset, 1.0);
		break;

	default:
		TOD_ASSERT(false);
		break;
	}

	// MCI doesn't support BPM/speed changes like BASS MOD files did
	// Keep default values for compatibility
	if (!aRestartingSong)
	{
		mBaseBPM = 155;
		mBaseModSpeed = 3;
	}
}

unsigned long Music::GetMusicOrder(MusicFile theMusicFile)
{
	TOD_ASSERT(theMusicFile != MusicFile::MUSIC_FILE_NONE);
	// MCI doesn't support MOD order tracking, return a simple counter
	static unsigned long sOrderCounter = 0;
	return sOrderCounter++;
}

void Music::MusicResyncChannel(MusicFile theMusicFileToMatch, MusicFile theMusicFileToSync)
{
	// MCI doesn't support MOD-style resyncing, so we just ensure volumes are synced
	// Volume mixing is handled by SetSongVolume
}

void Music::MusicResync()
{
	if (mCurMusicFileMain != MusicFile::MUSIC_FILE_NONE)
	{
		if (mCurMusicFileDrums != MusicFile::MUSIC_FILE_NONE)
			MusicResyncChannel(mCurMusicFileMain, mCurMusicFileDrums);
		if (mCurMusicFileHihats != MusicFile::MUSIC_FILE_NONE)
			MusicResyncChannel(mCurMusicFileMain, mCurMusicFileHihats);
	}
}

void Music::StartBurst()
{
	if (mMusicBurstState == MusicBurstState::MUSIC_BURST_OFF)
	{
		mMusicBurstState = MusicBurstState::MUSIC_BURST_STARTING;
		mBurstStateCounter = 400;
	}
}

void Music::FadeOut(int theFadeOutDuration)
{
	if (mCurMusicTune != MusicTune::MUSIC_TUNE_NONE)
	{
		mFadeOutCounter = theFadeOutDuration;
		mFadeOutDuration = theFadeOutDuration;
	}
}

void Music::UpdateMusicBurst()
{
	if (mMusicInterface == nullptr) {
		mMusicInterface = gSexyAppBase->mMusicInterface;
	}

	if (mApp->mBoard == nullptr)
		return;

	int aBurstScheme;
	if (mCurMusicTune == MusicTune::MUSIC_TUNE_DAY_GRASSWALK || mCurMusicTune == MusicTune::MUSIC_TUNE_POOL_WATERYGRAVES ||
		mCurMusicTune == MusicTune::MUSIC_TUNE_FOG_RIGORMORMIST || mCurMusicTune == MusicTune::MUSIC_TUNE_ROOF_GRAZETHEROOF)
		aBurstScheme = 1;
	else if (mCurMusicTune == MusicTune::MUSIC_TUNE_NIGHT_MOONGRAINS)
		aBurstScheme = 2;
	else
		return;

	int aPackedOrderMain = GetMusicOrder(mCurMusicFileMain);
	if (mBurstStateCounter > 0)
		mBurstStateCounter--;
	if (mDrumsStateCounter > 0)
		mDrumsStateCounter--;

	float aFadeTrackVolume = 0.0f;
	float aDrumsVolume = 0.0f;
	float aMainTrackVolume = 1.0f;
	switch (mMusicBurstState)
	{
	case MusicBurstState::MUSIC_BURST_OFF:
		if (mApp->mBoard->CountZombiesOnScreen() >= 10 || mBurstOverride == 1)
			StartBurst();
		break;
	case MusicBurstState::MUSIC_BURST_STARTING:
		if (aBurstScheme == 1)
		{
			aFadeTrackVolume = TodAnimateCurveFloat(400, 0, mBurstStateCounter, 0.0f, 1.0f, TodCurves::CURVE_LINEAR);
			if (mBurstStateCounter == 100)
			{
				mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_ON_QUEUED;
				mQueuedDrumTrackPackedOrder = aPackedOrderMain;
			}
			else if (mBurstStateCounter == 0)
			{
				mMusicBurstState = MusicBurstState::MUSIC_BURST_ON;
				mBurstStateCounter = 800;
			}
		}
		else if (aBurstScheme == 2)
		{
			if (mMusicDrumsState == MusicDrumsState::MUSIC_DRUMS_OFF)
			{
				mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_ON_QUEUED;
				mQueuedDrumTrackPackedOrder = aPackedOrderMain;
				mBurstStateCounter = 400;
			}
			else if (mMusicDrumsState == MusicDrumsState::MUSIC_DRUMS_ON_QUEUED)
				mBurstStateCounter = 400;
			else
			{
				aMainTrackVolume = TodAnimateCurveFloat(400, 0, mBurstStateCounter, 1.0f, 0.0f, TodCurves::CURVE_LINEAR);
				if (mBurstStateCounter == 0)
				{
					mMusicBurstState = MusicBurstState::MUSIC_BURST_ON;
					mBurstStateCounter = 800;
				}
			}
		}
		break;
	case MusicBurstState::MUSIC_BURST_ON:
		aFadeTrackVolume = 1.0f;
		if (aBurstScheme == 2)
			aMainTrackVolume = 0.0f;
		if (mBurstStateCounter == 0 && ((mApp->mBoard->CountZombiesOnScreen() < 4 && mBurstOverride == -1) || mBurstOverride == 2))
		{
			if (aBurstScheme == 1)
			{
				mMusicBurstState = MusicBurstState::MUSIC_BURST_FINISHING;
				mBurstStateCounter = 800;
				mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_OFF_QUEUED;
				mQueuedDrumTrackPackedOrder = aPackedOrderMain;
			}
			else if (aBurstScheme == 2)
			{
				mMusicBurstState = MusicBurstState::MUSIC_BURST_FINISHING;
				mBurstStateCounter = 1100;
				mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_FADING;
				mDrumsStateCounter = 800;
			}
		}
		break;
	case MusicBurstState::MUSIC_BURST_FINISHING:
		if (aBurstScheme == 1)
			aFadeTrackVolume = TodAnimateCurveFloat(800, 0, mBurstStateCounter, 1.0f, 0.0f, TodCurves::CURVE_LINEAR);
		else
			aMainTrackVolume = TodAnimateCurveFloat(400, 0, mBurstStateCounter, 0.0f, 1.0f, TodCurves::CURVE_LINEAR);
		if (mBurstStateCounter == 0 && mMusicDrumsState == MusicDrumsState::MUSIC_DRUMS_OFF)
			mMusicBurstState = MusicBurstState::MUSIC_BURST_OFF;
		break;
	}

	int aDrumsJumpOrder = -1;
	int aOrderMain = 0, aOrderDrum = 0;
	if (aBurstScheme == 1)
	{
		aOrderMain = HIWORD(aPackedOrderMain) / 128;
		aOrderDrum = HIWORD(mQueuedDrumTrackPackedOrder) / 128;
	}
	else if (aBurstScheme == 2)
	{
		aOrderMain = LOWORD(aPackedOrderMain);
		aOrderDrum = LOWORD(mQueuedDrumTrackPackedOrder);
		if (HIWORD(aPackedOrderMain) > 252)
			aOrderMain++;
		if (HIWORD(mQueuedDrumTrackPackedOrder) > 252)
			aOrderDrum++;
	}

	switch (mMusicDrumsState)
	{
	case MusicDrumsState::MUSIC_DRUMS_ON_QUEUED:
		if (aOrderMain != aOrderDrum)
		{
			aDrumsVolume = 1.0f;
			mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_ON;
			if (aBurstScheme == 2)
				aDrumsJumpOrder = (aOrderMain % 2 == 0) ? 76 : 77;
		}
		break;
	case MusicDrumsState::MUSIC_DRUMS_ON:
		aDrumsVolume = 1.0f;
		break;
	case MusicDrumsState::MUSIC_DRUMS_OFF_QUEUED:
		aDrumsVolume = 1.0f;
		if (aOrderMain != aOrderDrum && aBurstScheme == 1)
		{
			mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_FADING;
			mDrumsStateCounter = 50;
		}
		break;
	case MusicDrumsState::MUSIC_DRUMS_FADING:
		if (aBurstScheme == 2)
			aDrumsVolume = TodAnimateCurveFloat(800, 0, mDrumsStateCounter, 1.0f, 0.0f, TodCurves::CURVE_LINEAR);
		else
			aDrumsVolume = TodAnimateCurveFloat(50, 0, mDrumsStateCounter, 1.0f, 0.0f, TodCurves::CURVE_LINEAR);
		if (mDrumsStateCounter == 0)
			mMusicDrumsState = MusicDrumsState::MUSIC_DRUMS_OFF;
		break;
	}

	if (aBurstScheme == 1)
	{
		mMusicInterface->SetSongVolume(mCurMusicFileHihats, aFadeTrackVolume);
		mMusicInterface->SetSongVolume(mCurMusicFileDrums, aDrumsVolume);
	}
	else if (aBurstScheme == 2)
	{
		mMusicInterface->SetSongVolume(mCurMusicFileMain, aMainTrackVolume);
		mMusicInterface->SetSongVolume(mCurMusicFileDrums, aDrumsVolume);
		// MCI doesn't support MOD order jumping
	}
}

void Music::MusicUpdate()
{
	if (mApp == nullptr)
	{
		mApp = gLawnApp;
	}

	if (mFadeOutCounter > 0)
	{
		mFadeOutCounter--;
		if (mFadeOutCounter == 0)
			StopAllMusic();
		else
		{
			float aFadeLevel = TodAnimateCurveFloat(mFadeOutDuration, 0, mFadeOutCounter, 1.0f, 0.0f, TodCurves::CURVE_LINEAR);
			mMusicInterface->SetSongVolume(mCurMusicFileMain, aFadeLevel);
		}
	}

	if (mApp->mBoard == nullptr || !mApp->mBoard->mPaused)
	{
		UpdateMusicBurst();
		MusicResync();
	}
}

void Music::MakeSureMusicIsPlaying(MusicTune theMusicTune)
{
	if (mCurMusicTune != theMusicTune)
	{
		StopAllMusic();
		PlayMusic(theMusicTune, -1, -1);
	}
}

void Music::StartGameMusic()
{
	TOD_ASSERT(mApp->mBoard);

	if (mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_ZEN_GARDEN || mApp->mGameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_ZEN_GARDEN);
	else if (mApp->IsFinalBossLevel())
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_FINAL_BOSS_BRAINIAC_MANIAC);
	else if (mApp->IsWallnutBowlingLevel() || mApp->IsWhackAZombieLevel() || mApp->IsLittleTroubleLevel() || mApp->IsBungeeBlitzLevel() ||
		mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_SPEED)
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_MINIGAME_LOONBOON);
	else if (mApp->IsMiniBossLevel())
	{
		// Use ultimate.mp3 for mini-boss levels (final level of each world: 10, 20, 30, 40)
		StopAllMusic();
		mCurMusicFileMain = MusicFile::MUSIC_FILE_ULTIMATE;
		if (!mMusicInterface->IsPlaying((int)MusicFile::MUSIC_FILE_ULTIMATE))
			LoadSong(MusicFile::MUSIC_FILE_ULTIMATE, "sounds\\ultimate.mp3");
		PlayFromOffset(MusicFile::MUSIC_FILE_ULTIMATE, 0, 1.0);
		mCurMusicTune = MusicTune::MUSIC_TUNE_FINAL_BOSS_BRAINIAC_MANIAC; // Reuse this tune enum
	}
	else if (mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_COLUMN)
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_CONVEYER);
	else if (mApp->IsStormyNightLevel())
		StopAllMusic();
	else if (mApp->IsScaryPotterLevel() || mApp->IsIZombieLevel())
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_PUZZLE_CEREBRAWL);
	else if (mApp->mBoard->StageHasFog())
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_FOG_RIGORMORMIST);
	else if (mApp->mBoard->StageIsNight())
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_NIGHT_MOONGRAINS);
	else if (mApp->mBoard->StageHas6Rows())
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_POOL_WATERYGRAVES);
	else if (mApp->mBoard->StageHasRoof())
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_ROOF_GRAZETHEROOF);
	else
		MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_DAY_GRASSWALK);
}

void Music::GameMusicPause(bool thePause)
{
	if (thePause)
	{
		if (!mPaused && mCurMusicTune != MusicTune::MUSIC_TUNE_NONE)
		{
			mMusicInterface->PauseMusic((int)mCurMusicFileMain);
			mPaused = true;
		}
	}
	else if (mPaused)
	{
		if (mCurMusicTune != MusicTune::MUSIC_TUNE_NONE)
		{
			mMusicInterface->ResumeMusic((int)mCurMusicFileMain);
		}
		mPaused = false;
	}
}

int Music::GetNumLoadingTasks()
{
	return 500 * 9;  // 9 music files (main, day, night, pool, fog, roof, mini, boss, ultimate)
}