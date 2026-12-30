#pragma once

#include "CoreMinimal.h"

#include "game/box.h"

// What needs a material of its own. The color, the roughness and the metal are in the vertices.
struct FSurfaceKey
{
	Relief Bumps = Relief::None;
	Glow Light = Glow::None;
	Poster Picture = Poster::None;
	bool bTiled = false;
	bool bPanels = false;
	bool bGlass = false;
	bool bShard = false;  // of broken glass: easier to see
	bool bFace = false;  // the picture of the face of Lolo

	static FSurfaceKey Of(const Box& Block);
	static FSurfaceKey Of(const Surface& Look);

	bool HasPicture() const { return bFace || Light >= Glow::Code || Picture != Poster::None; }
	bool operator==(const FSurfaceKey&) const = default;
};

uint32 GetTypeHash(const FSurfaceKey& Key);
