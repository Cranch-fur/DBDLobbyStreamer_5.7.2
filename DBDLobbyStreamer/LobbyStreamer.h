#pragma once
#include "Utilities.h"
#include "GameThread.h"





class LobbyStreamer
{
private:
	static inline const std::wstring streamingLobbyCommandLineArgument = L"-StreamingLobby=";
	static inline const ULONGLONG updateIntervalMs = 100;
	static inline const ULONGLONG streamingLevelLookupTimeoutMs = 10000;
	static inline const ULONGLONG streamingLevelLoadTimeoutMs = 30000;

	struct StreamingLevelState
	{
		SDK::FName levelFName = SDK::FName();
		bool hasLevelFName = false;
		bool hasLoggedStreamingLevelLoaded = false;
		bool hasLoggedStreamingLevelMissing = false;
		bool hasLoggedStreamingLevelLoadTimeout = false;
		bool hasLoggedSetShouldBeLoaded = false;
		bool hasLoggedSetShouldBeVisible = false;
	};

	static inline std::vector<std::wstring> streamingLobbyLevelNames;
	static inline std::vector<StreamingLevelState> streamingLevelStates;

	static inline SDK::UWorld* currentWorld = nullptr;
	static inline SDK::ULevel* currentPersistentLevel = nullptr;
	static inline ULONGLONG firstAttemptTick = 0;
	static inline bool hasLoggedProcessedPersistentLevel = false;

	static bool ReadCommandLineArguments();
	static void StreamLobby();


public:
	static void Init();
};
