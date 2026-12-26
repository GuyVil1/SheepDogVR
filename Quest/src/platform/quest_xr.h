#pragma once
#include <SDL3/SDL.h>

int QuestBootstrap();
void QuestEnablePanel();
bool QuestPanelEnabled();
SDL_GPUDevice *QuestCreateDevice();
bool QuestPresent(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *frame, Uint32 w, Uint32 h);
void QuestShutdown();
