#include "LobbyStreamer.h"






bool LobbyStreamer::ReadCommandLineArguments()
{
	std::vector<std::wstring> processArguments = Utilities::CommandLine::GetArgumentsUtf16();
	for (std::wstring& arg : processArguments)
	{
		if (Utilities::String::StartsWith(arg, streamingLobbyCommandLineArgument) == false)
			continue;

		wprintf(L"[DBDLobbyStreamer] Found command line argument \"%ls\"\n", arg.c_str());

		std::vector<std::wstring> split = Utilities::String::Split(arg, L'=', false);
		if (split.size() >= 2 && split[1].empty() == false)
		{
			streamingLobbyLevelName = split[1];
			wprintf(L"[DBDLobbyStreamer] streamingLobbyLevelName = \"%ls\"\n", streamingLobbyLevelName.c_str());
			return true;
		}

		printf("[DBDLobbyStreamer] Invalid -StreamingLobby= command line argument value\n");
	}

	return false;
}

/* Runs on the game thread. */
void LobbyStreamer::StreamLobby()
{
	SDK::UWorld* world = SDK::UWorld::GetWorld();
	if (world == nullptr)
		return;

	/* Outside the lobby the level is forgotten, so a new lobby level at the same address is streamed again. */
	if (Utilities::Game::IsInMenuOrLobby(world) == false)
	{
		processedPersistentLevel = nullptr;
		attemptedPersistentLevel = nullptr;
		return;
	}

	if (world->PersistentLevel == processedPersistentLevel)
		return;

	if (hasStreamingLobbyLevelFName == false)
	{
		streamingLobbyLevelFName = SDK::UKismetStringLibrary::Conv_StringToName(SDK::FString(streamingLobbyLevelName.c_str()));
		hasStreamingLobbyLevelFName = true;
	}

	/* Logged once per lobby, the streaming level can take a few updates to appear. */
	if (world->PersistentLevel != attemptedPersistentLevel)
	{
		printf("[DBDLobbyStreamer] Attempting GetStreamingLevel()\n");
		attemptedPersistentLevel = world->PersistentLevel;
		firstAttemptTick = GetTickCount64();
		hasRequestedLevelLoaded = false;
		hasRequestedLevelVisible = false;
		hasLoggedStreamingLevelMissing = false;
		hasLoggedStreamingLevelLoadTimeout = false;
	}

	SDK::ULevelStreaming* levelStreaming = SDK::UGameplayStatics::GetStreamingLevel(world, streamingLobbyLevelFName);
	if (levelStreaming == nullptr)
	{
		/* Logged once per lobby, GetStreamingLevel() can return nothing while the level is still being registered. */
		if (hasLoggedStreamingLevelMissing == false && GetTickCount64() - firstAttemptTick >= streamingLevelLookupTimeoutMs)
		{
			wprintf(L"[DBDLobbyStreamer] Streaming level \"%ls\" wasn't found after %llu s\n",
				streamingLobbyLevelName.c_str(), static_cast<unsigned long long>(streamingLevelLookupTimeoutMs / 1000));
			hasLoggedStreamingLevelMissing = true;
		}
		return;
	}

	if (levelStreaming->IsLevelLoaded() == false && hasRequestedLevelLoaded == false)
	{
		levelStreaming->SetShouldBeLoaded(true);
		printf("[DBDLobbyStreamer] levelStreaming->SetShouldBeLoaded(true)\n");
		hasRequestedLevelLoaded = true;
	}

	if (levelStreaming->IsLevelVisible() == false && hasRequestedLevelVisible == false)
	{
		levelStreaming->SetShouldBeVisible(true);
		printf("[DBDLobbyStreamer] levelStreaming->SetShouldBeVisible(true)\n");
		hasRequestedLevelVisible = true;
	}

	if (levelStreaming->IsLevelLoaded() == false || levelStreaming->IsLevelVisible() == false)
	{
		/* Logged once per lobby, loading takes a few updates after SetShouldBeLoaded(true). */
		if (hasLoggedStreamingLevelLoadTimeout == false && GetTickCount64() - firstAttemptTick >= streamingLevelLoadTimeoutMs)
		{
			wprintf(L"[DBDLobbyStreamer] Streaming level \"%ls\" wasn't loaded and visible after %llu s\n",
				streamingLobbyLevelName.c_str(), static_cast<unsigned long long>(streamingLevelLoadTimeoutMs / 1000));
			hasLoggedStreamingLevelLoadTimeout = true;
		}
		return;
	}

	processedPersistentLevel = world->PersistentLevel;
	wprintf(L"[DBDLobbyStreamer] Streaming lobby \"%ls\" is loaded and visible\n", streamingLobbyLevelName.c_str());
	printf("[DBDLobbyStreamer] processedPersistentLevel = %s\n", processedPersistentLevel->GetFullName().c_str());
}




void LobbyStreamer::Init()
{
	printf("[DBDLobbyStreamer] Starting initialization sequence...\n");
	if (ReadCommandLineArguments() == false)
	{
		printf("[DBDLobbyStreamer] No -StreamingLobby= command line argument, nothing to stream\n");
		return;
	}

	while (Utilities::Game::IsInitialized() == false)
	{
		Sleep(10);
	}

	printf("[DBDLobbyStreamer] Game is initialized, hooking the game thread...\n");
	if (GameThread::Install(StreamLobby, updateIntervalMs) == false)
		printf("[DBDLobbyStreamer] Couldn't hook the game thread, the streaming lobby won't be streamed\n");
}
