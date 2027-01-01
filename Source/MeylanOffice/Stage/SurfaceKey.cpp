#include "Stage/SurfaceKey.h"

FSurfaceKey FSurfaceKey::Of(const Surface& Look)
{
	FSurfaceKey Key;
	Key.Bumps = Look.relief;
	Key.Light = Look.glow;
	Key.Picture = Look.poster;
	return Key;
}

FSurfaceKey FSurfaceKey::Of(const Box& Block)
{
	FSurfaceKey Key = Of(Block.surface);
	Key.bTiled = Block.tiled;
	Key.bPanels = Block.panels;
	Key.bGlass = Block.glass;
	return Key;
}

uint32 GetTypeHash(const FSurfaceKey& Key)
{
	return static_cast<uint32>(Key.Bumps) | static_cast<uint32>(Key.Light) << 6 | static_cast<uint32>(Key.Picture) << 12 |
		static_cast<uint32>(Key.bTiled) << 18 | static_cast<uint32>(Key.bPanels) << 19 | static_cast<uint32>(Key.bGlass) << 20 |
		static_cast<uint32>(Key.bFace) << 21 | static_cast<uint32>(Key.bShard) << 22;
}
