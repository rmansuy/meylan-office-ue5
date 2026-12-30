#pragma once

#include "CoreMinimal.h"

class UWorld;

// An empty world for one test, gone at its end.
class FTestStage
{
public:
	FTestStage();
	~FTestStage();
	FTestStage(const FTestStage&) = delete;
	FTestStage& operator=(const FTestStage&) = delete;

	UWorld& GetWorld() const { return *World; }
	void Play(float Seconds);  // the physics included

private:
	UWorld* World;
};
