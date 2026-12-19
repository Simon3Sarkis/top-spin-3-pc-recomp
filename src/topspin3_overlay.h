// topspin3 - the performance overlay's theme, font and HUD areas (see topspin3_overlay.cpp).

#pragma once

namespace rex {
class Runtime;
}

namespace ts3 {

// Sets the SDK overlay's hooks for Top Spin 3. Call once the runtime has its file system.
void SetupPerfOverlay(rex::Runtime* runtime);

}  // namespace ts3
