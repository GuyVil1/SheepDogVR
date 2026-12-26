#pragma once

// Record the actual menu labels during the historical panel pass.
void VR_MenuBegin(int page);
void VR_MenuLine(int y, const char *text, bool selected);
int VR_MenuPage();
constexpr int VR_CARD_W = 1536, VR_CARD_H = 768;
bool VR_MenuChanged();
bool VR_MenuRaster(unsigned int *pixels);
