#pragma once

#include "CoreMinimal.h"
#include "game/archive.h"

#include "Packet.generated.h"

// The bytes of the rules, on their way from one computer to another.
USTRUCT()
struct FPacket
{
	GENERATED_BODY()

	static constexpr uint32 Longest = 16 * 1024;

	Archive::Bytes Bytes;

	bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess);
};

template <>
struct TStructOpsTypeTraits<FPacket> : public TStructOpsTypeTraitsBase2<FPacket>
{
	enum { WithNetSerializer = true };
};
