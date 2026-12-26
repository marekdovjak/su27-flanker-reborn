// The light of the editor's map (.claude/docs/render-map.md): the ground's hills and the objects on it lit alike.
#pragma once

namespace reborn::render::map
{

// Toward the light: from the north-west, as maps are drawn, so that a hill is not seen as a hollow (north, up, east).
inline constexpr float kMapLight[3] = {0.53f, 0.72f, -0.45f};

} // namespace reborn::render::map
