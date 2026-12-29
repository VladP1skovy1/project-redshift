// Copyright Epic Games, Inc. All Rights Reserved.

#include "EmptyGameMode.h"
#include "Session/PlayerSessionStateSubsystem.h"

AEmptyGameMode::AEmptyGameMode()
{
	// stub
}

AActor* AEmptyGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (UPlayerSessionStateSubsystem* SessionSubsystem = UPlayerSessionStateSubsystem::Get(this))
	{
		if (AActor* TaggedStart = SessionSubsystem->FindPendingTaggedPlayerStart(GetWorld(), true))
		{
			return TaggedStart;
		}
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}
