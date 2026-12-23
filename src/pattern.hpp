// Backgrounds in the colours of a theme.
#pragma once

#include "reborn/theme.hpp"

namespace reborn {

[[nodiscard]] Image makeBackground(const Theme& theme, int width, int height);

}  // namespace reborn
