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

	static inline std::wstring streamingLobbyLevelName = L"";

	static inline SDK::FName streamingLobbyLevelFName = SDK::FName();
	static inline bool hasStreamingLobbyLevelFName = false;

	static inline SDK::ULevel* processedPersistentLevel = nullptr;
	static inline SDK::ULevel* attemptedPersistentLevel = nullptr;
	static inline ULONGLONG firstAttemptTick = 0;
	static inline bool hasRequestedLevelLoaded = false;
	static inline bool hasRequestedLevelVisible = false;
	static inline bool hasLoggedStreamingLevelMissing = false;
	static inline bool hasLoggedStreamingLevelLoadTimeout = false;

	static bool ReadCommandLineArguments();
	static void StreamLobby();


public:
	static void Init();
};
