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
			std::vector<std::wstring> levelNames = Utilities::String::Split(split[1], L',', true);
			if (levelNames.empty() == false)
			{
				streamingLobbyLevelNames.clear();
				streamingLevelStates.clear();

				for (std::wstring& levelName : levelNames)
				{
					if (std::find(streamingLobbyLevelNames.begin(), streamingLobbyLevelNames.end(), levelName) != streamingLobbyLevelNames.end())
						continue;

					streamingLobbyLevelNames.push_back(levelName);
					streamingLevelStates.emplace_back();
					wprintf(L"[DBDLobbyStreamer] streamingLobbyLevelName = \"%ls\"\n", levelName.c_str());
				}

				if (streamingLobbyLevelNames.empty() == false)
					return true;
			}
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

	/* Outside the lobby the levels are forgotten, so a new lobby level at the same address is streamed again. */
	if (Utilities::Game::IsInMenuOrLobby(world) == false)
	{
		currentWorld = nullptr;
		currentPersistentLevel = nullptr;
		return;
	}

	if (world->PersistentLevel == nullptr)
		return;

	if (streamingLevelStates.size() != streamingLobbyLevelNames.size())
		return;

	/* Logged once per lobby, the streaming levels can take a few updates to appear. */
	if (world != currentWorld || world->PersistentLevel != currentPersistentLevel)
	{
		printf("[DBDLobbyStreamer] Attempting GetStreamingLevel()\n");
		currentWorld = world;
		currentPersistentLevel = world->PersistentLevel;
		firstAttemptTick = GetTickCount64();
		hasLoggedProcessedPersistentLevel = false;

		for (StreamingLevelState& state : streamingLevelStates)
		{
			state.hasLoggedStreamingLevelLoaded = false;
			state.hasLoggedStreamingLevelMissing = false;
			state.hasLoggedStreamingLevelLoadTimeout = false;
			state.hasLoggedSetShouldBeLoaded = false;
			state.hasLoggedSetShouldBeVisible = false;
		}
	}

	for (size_t i = 0; i < streamingLobbyLevelNames.size(); i++)
	{
		const std::wstring& levelName = streamingLobbyLevelNames[i];
		StreamingLevelState& state = streamingLevelStates[i];

		if (state.hasLevelFName == false)
		{
			state.levelFName = SDK::UKismetStringLibrary::Conv_StringToName(SDK::FString(levelName.c_str()));
			state.hasLevelFName = true;
		}

		SDK::ULevelStreaming* levelStreaming = SDK::UGameplayStatics::GetStreamingLevel(world, state.levelFName);
		if (levelStreaming == nullptr)
		{
			/* Logged once per lobby, GetStreamingLevel() can return nothing while the level is still being registered. */
			if (state.hasLoggedStreamingLevelMissing == false && GetTickCount64() - firstAttemptTick >= streamingLevelLookupTimeoutMs)
			{
				wprintf(L"[DBDLobbyStreamer] Streaming level \"%ls\" wasn't found after %llu s\n",
					levelName.c_str(), static_cast<unsigned long long>(streamingLevelLookupTimeoutMs / 1000));
				state.hasLoggedStreamingLevelMissing = true;
			}
			continue;
		}

		/*
			Network clients can reset the lobby's streaming flags after the map has loaded, so keep requesting each level
			every update until it stays loaded and visible instead of relying on a single call during map load.
		*/
		if (levelStreaming->IsLevelLoaded() == false || levelStreaming->ShouldBeLoaded() == false)
		{
			levelStreaming->SetShouldBeLoaded(true);
			if (state.hasLoggedSetShouldBeLoaded == false)
			{
				printf("[DBDLobbyStreamer] levelStreaming->SetShouldBeLoaded(true) for \"%s\"\n", Utilities::String::ToString(levelName).c_str());
				state.hasLoggedSetShouldBeLoaded = true;
			}
		}

		if (levelStreaming->IsLevelVisible() == false)
		{
			levelStreaming->SetShouldBeVisible(true);
			if (state.hasLoggedSetShouldBeVisible == false)
			{
				printf("[DBDLobbyStreamer] levelStreaming->SetShouldBeVisible(true) for \"%s\"\n", Utilities::String::ToString(levelName).c_str());
				state.hasLoggedSetShouldBeVisible = true;
			}
		}

		if (levelStreaming->IsLevelLoaded() == false || levelStreaming->IsLevelVisible() == false)
		{
			/* Logged once per lobby, loading takes a few updates after SetShouldBeLoaded(true). */
			if (state.hasLoggedStreamingLevelLoadTimeout == false && GetTickCount64() - firstAttemptTick >= streamingLevelLoadTimeoutMs)
			{
				wprintf(L"[DBDLobbyStreamer] Streaming level \"%ls\" wasn't loaded and visible after %llu s\n",
					levelName.c_str(), static_cast<unsigned long long>(streamingLevelLoadTimeoutMs / 1000));
				state.hasLoggedStreamingLevelLoadTimeout = true;
			}
			continue;
		}

		if (state.hasLoggedStreamingLevelLoaded == false)
		{
			state.hasLoggedStreamingLevelLoaded = true;
			wprintf(L"[DBDLobbyStreamer] Streaming lobby \"%ls\" is loaded and visible\n", levelName.c_str());

			if (hasLoggedProcessedPersistentLevel == false)
			{
				hasLoggedProcessedPersistentLevel = true;
				printf("[DBDLobbyStreamer] processedPersistentLevel = %s\n", world->PersistentLevel->GetFullName().c_str());
			}
		}
	}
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
