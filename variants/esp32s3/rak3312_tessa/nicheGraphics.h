#pragma once

#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "graphics/niche/TessaUI/TessaUI.h"

void setupNicheGraphics()
{
    TessaUI::UI::begin();
}
#endif
