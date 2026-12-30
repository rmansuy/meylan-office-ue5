#include "Tests/TestStage.h"

#include "Engine/Engine.h"
#include "Engine/World.h"

FTestStage::FTestStage()
{
	World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("TestStage"));
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->bShouldSimulatePhysics = true;
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
}

FTestStage::~FTestStage()
{
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
}

void FTestStage::Play(float Seconds)
{
	constexpr float Step = 1.0f / 60;
	for (float Time = 0; Time < Seconds; Time += Step)
	{
		World->Tick(LEVELTICK_All, Step);
		++GFrameCounter;
	}
}
