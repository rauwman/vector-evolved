#pragma once
// The wide picture behind the game's page in Steam: a moment of a round, drawn on the player's computer.
#include <optional>
#include <string>

#include "pictures.h"

namespace gw2::steam {

// scene: our packaging/steam-background.bin with places, sizes and colors. shapes: Data.bin of the player's copy, which
// has the lines of the ships. Gives nothing when one of them can't be read.
std::optional<Pixels> DrawBackground(const std::string& scene, const std::string& shapes);

}  // namespace gw2::steam
