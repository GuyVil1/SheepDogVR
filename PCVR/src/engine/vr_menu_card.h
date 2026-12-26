#pragma once

// Record the actual menu labels during the historical panel pass.
enum { VR_CARD_DIALOGUE = 300, VR_CARD_SIGN, VR_CARD_FRAME, VR_CARD_PROMPT };
void VR_NewTextBank();
void VR_RememberText(const char *text);
const char *VR_PlainText(const char *text);
void VR_PromptBegin();
void VR_PromptEnd();
bool VR_InPrompt();
void VR_PromptSelection(bool selected);
void VR_QueueSpeech(const char *text);
bool VR_HasSpeech();
void VR_ClearSpeech();
int VR_SpeechHeight();
void VR_CardGlyph(unsigned char ch, int x, int y, int pitch);
void VR_MenuBegin(int page);
void VR_MenuLine(int y, const char *text, bool selected);
int VR_MenuPage();
constexpr int VR_CARD_W = 1536, VR_CARD_H = 768;
bool VR_MenuChanged();
bool VR_MenuRaster(unsigned int *pixels);
