#pragma once

#include "CoreMinimal.h"

#include "core/mat4.h"
#include "core/vec3.h"

// From the space of the rules (metres, Y up, north is -Z, east is +X) to the one of Unreal
// (centimetres, Z up, north is +X, east is +Y).
struct FUnits
{
	static FVector Place(Vec3 P) { return FVector(-P.z, P.x, P.y) * 100.0; }
	static FVector Direction(Vec3 D) { return FVector(-D.z, D.x, D.y); }
	static FVector Size(Vec3 S) { return FVector(S.z, S.x, S.y) * 100.0; }
	static FRotator Look(float Yaw, float Pitch) { return FRotator(FMath::RadiansToDegrees(Pitch), FMath::RadiansToDegrees(Yaw), 0); }
	static FColor Color(Vec3 C);
	static FTransform Transform(const Mat4& M);
};
