#pragma once
#include "fzero_online.h"
#include "netplay/snes_netplay.h"
#include "netplay/snes_host_lobby.h"
#include <stddef.h>
const SnesHostLobbyOpts *FzeroLobbyOptions(void);
int FzeroNetplayConfigure(SnesNetplayConfig *,int,int,char *,size_t);
int FzeroNetplayReady(char *,size_t);
void FzeroNetplayModeChanged(int active);
bool FzeroNetplayRequested(void);
FzeroViewport FzeroNetplayViewport(const FzeroVideoSettings *,int,int);
void FzeroNetplayObserve(void);
void FzeroNetplayStop(void);
