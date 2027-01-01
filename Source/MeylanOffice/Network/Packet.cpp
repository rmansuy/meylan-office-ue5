#include "Network/Packet.h"

bool FPacket::NetSerialize(FArchive& Ar, UPackageMap*, bool& bOutSuccess)
{
	uint32 Length = static_cast<uint32>(Bytes.size());
	Ar.SerializeIntPacked(Length);
	bOutSuccess = !Ar.IsError() && Length <= Longest;
	if (!bOutSuccess)
	{
		Ar.SetError();
		return true;
	}
	if (Ar.IsLoading()) Bytes.assign(Length, 0);
	if (Length > 0) Ar.Serialize(Bytes.data(), Length);
	bOutSuccess = !Ar.IsError();
	return true;
}
