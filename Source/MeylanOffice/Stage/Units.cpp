#include "Stage/Units.h"

FColor FUnits::Color(Vec3 C)
{
	const auto Byte = [](float V) { return static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(V, 0.0f, 1.0f) * 255.0f)); };
	return FColor(Byte(C.x), Byte(C.y), Byte(C.z));
}

FTransform FUnits::Transform(const Mat4& M)
{
	const auto Column = [&](int32 I) { return Vec3{M.m[I * 4], M.m[I * 4 + 1], M.m[I * 4 + 2]}; };
	const Vec3 X = Column(0), Y = Column(1), Z = Column(2);
	return FTransform(FMatrix(Direction(Z * -1.0f), Direction(X), Direction(Y), Place(Column(3))));
}
