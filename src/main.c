/* F-Zero content, race selection and composition policy over the shared host. */
#include "desktop/host_main.h"
#include "desktop/host_api.h"
#include "desktop/content_prepare.h"
#include "desktop/config.h"
#include "desktop/sdl_compat.h"
#include "snesrecomp_rom_identity.h"
#include "common_rtl.h"
#include "host_paths.h"
#include "post_mortem.h"
#include "snes/ppu.h"
#include "snes/snes.h"
#include "spc_player.h"
#include "snes_osd.h"
#include "debug_server.h"
#include "snes_runahead.h"
#include "fzero_build.h"
#include "fzero_runtime.h"
#include "fzero_renderer.h"
#include "host_report.h"
#include "fzero_mods.h"
#include "fzero_tracks.h"
#include "fzero_packs.h"
#include "fzero_content_ui.h"
#include "fzero_gameplay.h"
#include "fzero_patch_data.h"
#include "fzero_vehicles.h"
#include "fzero_deluxe.h"
#include "fzero_msu.h"
#include "fzero_callouts.h"
#include "fzero_local.h"
#include "fzero_local_mode.h"
#include "fzero_local_controls.h"
#include "fzero_vs_menu.h"
#include "fzero_online.h"
#include "fzero_capture.h"
#include "fzero_course_runtime.h"
#include "fzero_host_policy.h"
#include "fzero_netplay.h"
#include "fzero_netplay_mods.h"
#include "fzero_machine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __ANDROID__
extern void FzeroAndroidPrepare(void);
extern uint32_t FzeroAndroidInput(void);
extern void FzeroAndroidCommands(int *,int *);
#endif
static FzeroVideoSettings g_video;
static const char *kVideoConfig="fzero-video.ini";
static char video_path[2048],rom_path[2048];
static bool music_enabled=true,local_available,title_picker,first_frame=true;
static bool force_local,force_stock,preparing_course;
static bool explicit_players;
static char helpers_dir[2048];
static const char default_config[]=
  "[Graphics]\nWindowScale = 3\nFullscreen = 0\n"
  "[Sound]\nAudioFreq = 32040\nAudioChannels = 2\nAudioSamples = 512\nMsu1Enabled = 1\n"
  "[GamepadMap]\nGamepadDeadzone = 8192\n"
  "[Rewind]\nEnabled = 1\nDepth = 50\nInterval = 15\n"
  "[KeyMap]\nKeyMapVersion = 2\nRewind = F8\nToggleRenderer = None\nSaveStateMenu = F7\n"
  "Load = F1,F2,F3,F4\nSave = Shift+F1,Shift+F2,Shift+F3,Shift+F4\n";
static FzeroLocalControls *controls;
static FzeroVersusConfig local_config={0,{0,1,2,3},2};
static FzeroViewport viewport;
static uint32_t pixels[FZERO_MAX_WIDTH*2*448];
static uint32_t *hd_pixels;
static size_t hd_capacity;
static unsigned hd_scale,gpu_effective_scale;
unsigned FzeroHostEffectiveScale(void) {return gpu_effective_scale?gpu_effective_scale:FzeroHdScale();}
static unsigned local_players=2;
static double present_alpha=1;
const FzeroVideoSettings *FzeroHostVideoSettings(void) {return &g_video;}
FzeroViewport FzeroHostViewport(void) {return viewport;}
static bool begin_capture(void) {
  bool ok=FzeroCaptureStart(g_video.crash_replay,FzeroHostDiagnosticsDirectory(),&g_video);
  if(ok)FzeroHostCaptureMetadata();
  return ok;
}

void FzeroHdLayoutShutdown(void);
int FzeroHdLayoutCompose(struct SnesHdGpu *,unsigned,unsigned,unsigned,int,struct SnesHdGpuImage *);
static int soundtrack_count(void *ctx) {
  (void)ctx;
  int count = 0;
  while (FzeroPacksSoundtrackId((unsigned)count)) ++count;
  return count;
}
static int soundtrack_choice(void *ctx, int index, RecompLauncherCMusicChoice *out) {
  (void)ctx;
  const char *id = index < 0 ? NULL : FzeroPacksSoundtrackId((unsigned)index);
  if (!id || !out) return 0;
  memset(out, 0, sizeof(*out));
  snprintf(out->id, sizeof(out->id), "%s", id);
  snprintf(out->name, sizeof(out->name), "%s", FzeroPacksSoundtrackName(id));
  return 1;
}
static const char *soundtrack_selected(void *ctx) { (void)ctx; return FzeroPacksSelectedSoundtrack(); }
static int soundtrack_select(void *ctx, const char *id) {
  (void)ctx;
  return FzeroPacksSelectSoundtrack(id) && FzeroTracksSave();
}
static const RecompLauncherCMusicProvider soundtrack_provider = {
  .choice_count = soundtrack_count, .choice_get = soundtrack_choice,
  .selected = soundtrack_selected, .select = soundtrack_select,
  .description = "Import stock/expanded MSU-1 ZIPs or custom F-Zero Forever packs. "
      "Custom manifests can replace original and/or custom course music. "
      "Other custom courses keep their pack music; missing songs use SNES music. "
      "Menu music follows this choice unless overridden in Mods.",
  .import_type_id = "music", .folder_type_id = "music-folder"
};
static int content_changed(void *ctx, const char *id, int action) {
  RecompLauncherCSettings *settings = ctx;
  char selected[96];
  snprintf(selected, sizeof(selected), "%s", FzeroPacksSelectedSoundtrack());
  if (action > 0 && !FzeroPacksSelectSoundtrack(id)) return 0;
  if (action < 0 && !strcmp(selected, id)) FzeroPacksSelectSoundtrack("");
  if (action == 2) settings->msu1_enabled = 1;
  return FzeroTracksSave();
}

#ifndef __ANDROID__
static void load_preparation_notice(void) {
  char notice[2048]={0};
  FILE *file=fopen("mods/.bundled-status.txt","rb");
  if(file) {
    size_t size=fread(notice,1,sizeof(notice)-1,file);fclose(file);
    while(size && (notice[size-1]=='\n' || notice[size-1]=='\r'))notice[--size]=0;
  }
  FzeroModsNotePreparation(notice);
}
static void store_preparation_failure(const char *notice) {
  FzeroModsNotePreparation(notice);
  FILE *file=fopen("mods/.bundled-status.txt","wb");
  if(file) {fprintf(file,"%s\n",notice);fclose(file);}
  else fprintf(stderr,"[courses] Could not save the preparation notice\n");
}
#endif
static void configure(void) {
  if(!snesrecomp_install_dir_path("",helpers_dir,sizeof(helpers_dir)))
    snprintf(helpers_dir,sizeof(helpers_dir),".");
  const char *custom=getenv("FZERO_VIDEO_CONFIG");
  if(custom && *custom) kVideoConfig=custom;
  else if(snesrecomp_exe_dir_path("fzero-video.ini",video_path,sizeof(video_path))) kVideoConfig=video_path;
  if(!FzeroVideoLoad(&g_video,kVideoConfig)) fprintf(stderr,"[fzero] Invalid video fields use defaults\n");
  if(force_stock) FzeroVideoStock(&g_video);
  if(force_local)g_video.local_two_player=true;
  if(!explicit_players)local_config.player_count=(uint8_t)g_video.local_players;
  local_players=local_config.player_count;
  const char *root=getenv("FZERO_TRACK_PACKS");
  if(!FzeroTracksInit(root?root:"mods/track-packs",true)) Die(FzeroTracksError());
#ifdef __ANDROID__
  FzeroTrackLoaderEnable(false);
  FzeroModsNotePreparation("Included community course packs are unavailable on Android; original courses remain available.");
#else
  load_preparation_notice();
#endif
}
#ifndef __ANDROID__
/* Mods-page builds of the included packs (CGP preset, Track Pack Loader).
 * The receipt is written by tools/bundled_runtime.py after a complete,
 * warning-free preparation; the catalog loaded at startup already has it. */
static bool included_built(void) {
  FILE *receipt=fopen("mods/.bundled-runtime.json","rb");
  if(receipt)fclose(receipt);
  return receipt!=NULL;
}
static bool included_build(const char *image,char *error,size_t error_size) {
  char reason[2048]={0};
  if(!image || !*image) {snprintf(error,error_size,"Choose your original F-Zero (USA) game image first.");return false;}
  const uint32_t start = SDL_GetTicks();
  if(!FzeroPrepareBundledCourses(image,"mods",helpers_dir,reason,sizeof(reason),NULL)) {
    fprintf(stderr,"[courses] %s\n",reason);
    store_preparation_failure("Included courses could not be prepared; stock courses remain available.");
    snprintf(error,error_size,"%s",*reason?reason:"Unable to prepare the included courses from the selected game image.");
    return false;
  }
  FzeroModsNotePreparation(reason);
  FzeroModsNoteBundledMusic(FzeroMsuHasInstalledMusic());
  if(!FzeroTracksReload()) {
    store_preparation_failure("Included courses could not be loaded; stock courses remain available.");
    snprintf(error,error_size,"%s",FzeroTracksError());
    return false;
  }
  fprintf(stderr,"[courses] built from the selected image for Mods in %.1f s\n",
          (uint32_t)(SDL_GetTicks()-start)/1000.0);
  return true;
}
#endif
static const RecompLauncherCModProvider *mods(void) {
#ifndef __ANDROID__
  FzeroModsSetIncludedBuild(included_build,included_built);
#endif
  return FzeroModsProvider(&g_video,kVideoConfig,FzeroMsuHasInstalledMusic());
}
static void launcher(RecompLauncherCGameInfo *info,RecompLauncherCSettings *settings) {
  settings->msu1_enabled=music_enabled;
  info->msu1_managed=1;info->managed_music=&soundtrack_provider;
  info->msu1_note="Missing course music uses the original SNES soundtrack.";
#ifndef __ANDROID__
  info->custom_content=FzeroContentProvider("mods",helpers_dir);
  FzeroContentSetChangeCallback(content_changed,settings);
#endif
#if defined(SNES_HAS_LOBBY_CLIENT)
  info->mods=FzeroNetplayMods(info->mods);
  info->netplay_mode_changed=FzeroNetplayModeChanged;
#endif
}
static void launcher_closed(RecompLauncherCSettings *settings) {
  (void)FzeroContentShutdown();
  bool chosen=settings->msu1_enabled!=0;
  if(chosen!=music_enabled)g_config_dirty=true;
  music_enabled=chosen;
}
#ifndef __ANDROID__
static void prepare_content(const char *path) {
  char reason[2048]={0};
  if(!FzeroPrepareBundledCourses(path,"mods",helpers_dir,reason,sizeof(reason),
                                SnesHostContentPreparationWorkStarted)) {
    fprintf(stderr,"[courses] %s\n",reason);
    store_preparation_failure("Included courses could not be prepared; stock courses remain available.");
    FzeroTrackLoaderEnable(false);
    return;
  }
  FzeroModsNotePreparation(reason);
  const char *registry=getenv("FZERO_TRACK_PACKS");
  if(!FzeroTracksInit(registry?registry:"mods/track-packs",true)) {
    store_preparation_failure("Included courses could not be loaded; stock courses remain available.");
    FzeroTrackLoaderEnable(false);
  }
}
#endif
static int prepare_rom(uint8_t **rom,size_t *size,const char *path) {
  if(*size==0x80200) {memmove(*rom,*rom+512,*size-512);*size-=512;}
  if(!FzeroGameplayPreparePatchData(*rom,*size))return 0;
  snprintf(rom_path,sizeof(rom_path),"%s",path);
  local_available=g_video.local_two_player || FzeroNetplayRequested();
  const char *deluxe=getenv("FZERO_DELUXE_DATA");
  if(!deluxe || !*deluxe)deluxe="assets/patches/bs-deluxe-usa.bps";
  const char *music=getenv("SNESRECOMP_MSU1");
  if(!music || !*music || !strcmp(music,"auto"))music=music_enabled?"mods/packs/installed-music":"";
  bool cgp=*music && strcmp(music,"off") && strcmp(music,"0") && !FzeroMsuHasLegacyPatch(music);
  g_video.gameplay.enabled&=~(1u<<FZERO_RULE_MSU);
  if(cgp)g_video.gameplay.enabled|=1u<<FZERO_RULE_MSU;
  bool versus=FzeroNetplayRequested() || force_local;
  if(!(versus?FzeroMsuConfigureVersus(music,cgp,path):FzeroMsuConfigure(music,cgp,path))) {
    fprintf(stderr,"[fzero-msu1] %s; using SNES music\n",FzeroMsuError());
    (void)FzeroMsuConfigure("",false,path);music="";cgp=false;
    g_video.gameplay.enabled&=~(1u<<FZERO_RULE_MSU);
  }
  if(local_available && !FzeroLocalModeInit(*rom,*size,path,deluxe,music,cgp))return 0;
  FzeroGameplaySettings rules=versus?(FzeroGameplaySettings){0}:g_video.gameplay;
  FzeroGameplayConfigure(&rules,versus?false:g_video.bs_deluxe,g_video.bs_tracks);
  size_t stock_size=*size;uint8_t *stock_copy=malloc(stock_size);
  if(!stock_copy)return 0;memcpy(stock_copy,*rom,stock_size);
  if(!FzeroTracksPrepare(rom,size,versus?false:g_video.bs_deluxe,deluxe)) {
    fprintf(stderr,"[fzero] %s; %s; starting stock\n",FzeroTracksError(),FzeroDeluxeError());
    if(FzeroNetplayRequested()){free(stock_copy);return 0;}
    free(*rom);*rom=stock_copy;*size=stock_size;stock_copy=NULL;
    g_video.bs_deluxe=false;g_video.bs_tracks=false;
    rules=(FzeroGameplaySettings){0};
    g_video.gameplay=rules; /* Session fallback; preserve the saved preferences. */
    FzeroGameplayConfigure(&rules,false,false);
    FzeroTrackLoaderEnable(false);
    if(!FzeroTracksPrepare(rom,size,false,deluxe))return 0;
  }
  free(stock_copy);
  return 1;
}
static const RtlGameInfo *select_game(void) {
  return FzeroNetplayRequested() || force_local ? FzeroLocalGameInfo():FzeroGameInfo();
}
static void ready(void) {
  /* The host delivers players 3 and 4 only through a multitap. On port 2 it
   * leaves player 1's standard pad, which the cartridge's menus read, alone;
   * on port 1 it would redirect auto-read to banks they never select. */
  RtlSetMultitap(1,local_available && !FzeroNetplayRequested());
  FzeroVsMenuConfigure(local_available);
  if(force_local) {
    if(!FzeroLocalConfigure(local_config) || !FzeroLocalSelectSaveRoot())Die("Cannot start the selected local race");
    controls=FzeroLocalControlsCreate(local_config,getenv("FZERO_TEST_LOCAL_READY")!=NULL);
    if(!controls)Die("Cannot open local race selection");
  }
  if(!FzeroTracksSelectSaveRoot())Die(FzeroTracksError());
  if(!FzeroMsuSelectSaveRoot())Die(FzeroMsuError());
  FzeroSetDeferredPresentation(true);
  recomp_post_mortem_set_game_section(FzeroCaptureReport);
  snes_osd_set_fps_visible(g_video.fps_readout);
}
static void spc_initialize(SpcPlayer *p) {(void)p;}
static void spc_upload(SpcPlayer *p,const uint8_t *data) {(void)p;(void)data;}
static SpcPlayer *create_spc(void) {
  static SpcPlayer player={.initialize=spc_initialize,.upload=spc_upload};
  if(!FzeroCalloutsConfigure(g_video.lap_callouts,g_video.lap_boost_wav,g_video.final_lap_wav,
      g_video.lap_boost_second_lap_only,g_video.finish_wav)) fprintf(stderr,"[fzero] Callout WAV unavailable\n");
  if(!begin_capture())fprintf(stderr,"[fzero] Recording unavailable\n");
  return &player;
}
static void before(void) {
  if(first_frame) {first_frame=false;if(!FzeroCaptureReplayLoad())Die("Incompatible diagnostic checkpoint");}
}
static void reset(void) {
  FzeroTracksSavesFinish();
  if(controls)FzeroLocalControlsLoaded(controls);
}
static void stop(void) {
  FzeroCaptureStop();FzeroDiagnosticsStop();FzeroTracksSavesFinish();
  (void)FzeroContentShutdown();FzeroNetplayStop();
  FzeroLocalControlsDestroy(controls);controls=NULL;
  FzeroLocalModeShutdown();FzeroCalloutsShutdown();
  FzeroRendererShutdown();FzeroHdLayoutShutdown();FzeroSetMode7Hd(0,NULL,0);free(hd_pixels);hd_pixels=NULL;
}
static void prepare(int dw,int dh,int *w,int *h) {
  bool split=controls || (FzeroLocalEnabled()&&!FzeroOnlineEnabled());
  unsigned cols=split && local_players>2?2:1;
  viewport=FzeroNetplayViewport(&g_video,dw/(int)cols,split?dh/2:dh);
  if(cols==2) {viewport.width*=2;viewport.extra=(viewport.width-256)/2;}
  FzeroSetViewport(viewport);*w=viewport.width;*h=224;
  g_config.mode7.enabled=g_video.hd_mode7;
  g_config.mode7.scale=g_video.hd_scale;g_config.mode7.supersample=g_video.hd_supersample;
  bool gpu=false;
#if !defined(__ANDROID__) && !SNESRECOMP_SDL_GLES2_ONLY
  gpu=g_video.hd_mode7 && g_config.output_method==kOutputMethod_OpenGL;
#endif
  FzeroRendererSetSupersample(g_video.hd_supersample);
  FzeroRendererSetSmoothTurn(g_video.hd_mode7 && g_video.hd_smooth_turn);
  FzeroSetGpuHd(gpu);
  unsigned scale=g_video.hd_mode7?g_video.hd_scale:1;
  if(scale>FZERO_HD_SCALE_MAX)scale=FZERO_HD_SCALE_MAX;
  if(gpu && scale>4)scale=4;
  if(split && local_players>2 && scale>2)scale=2;
  size_t needed=(size_t)viewport.width*(split?448:224)*scale*scale;
  if(g_video.hd_mode7 && needed>hd_capacity) {
    uint32_t *next=realloc(hd_pixels,needed*4);
    if(!next)Die("Cannot allocate portable HD frame");hd_pixels=next;hd_capacity=needed;
  }
  hd_scale=scale;
  FzeroSetMode7Hd(g_video.hd_mode7?scale:0,hd_pixels,hd_capacity);
  if(!gpu)FzeroModsNoteHdScale(g_video.hd_scale,g_video.hd_supersample,g_video.hd_mode7?scale:0);
}
static void begin_raster(unsigned frame) {
  (void)frame;FzeroBeginDrawing((uint8_t *)pixels,(size_t)viewport.width*4);
}
static int present(const uint8_t *field,int w,int h,int dw,int dh,SnesDesktopPresentSurface *out) {
  (void)field;(void)w;(void)h;(void)dw;(void)dh;
  FzeroBeginDrawing((uint8_t *)pixels,(size_t)viewport.width*4);
  present_alpha=snesrecomp_host_present_alpha();
  if(controls && FzeroLocalControlsSetup(controls))FzeroSetGpuHd(false);
  FzeroPresent(present_alpha);
  snes_osd_note_presentation();
  unsigned height=controls?448:(unsigned)FzeroFrameHeight();
  if(controls && FzeroLocalControlsSetup(controls)) {
    FzeroLocalControlsDraw(controls,pixels,viewport.width,448);
  }
  const uint32_t *image=pixels;unsigned scale=1;
  if(!controls || !FzeroLocalControlsSetup(controls)) {
    if(FzeroHdFrame()) {image=FzeroHdFrame();scale=FzeroHdScale();}
  }
  *out=(SnesDesktopPresentSurface){.pixels=image,.pitch=(size_t)viewport.width*scale*4,
      .width=viewport.width*(int)scale,.height=(int)height*(int)scale};
  return 1;
}
static void hd_presented(unsigned requested,unsigned effective) {
  gpu_effective_scale=effective;
  FzeroModsNoteHdScale(requested,g_video.hd_supersample,effective?effective:FzeroHdFrame()?hd_scale:0);
}
static void prepare_course(void) {
  preparing_course=true;
  for(unsigned n=0;n<2400 && !FzeroLocalSession();++n) {
    (void)RtlRunFrame(0);FzeroDrawPpuFrame();
    if(g_fail || !FzeroLastLleResult())Die("Native VS course preparation failed");
    int16_t discarded[1068];RtlRenderAudio(discarded,534,2);
  }
  preparing_course=false;
  if(!FzeroLocalSession())Die("Native VS preparation did not reach the grid");
}
static double presentation_hz(double refresh) {
  return g_video.fps_enabled?FzeroPresentationHz(g_video.fps,refresh):0;
}
static void geometry(int w,int h,int dw,int dh,SnesDisplayViewport *out) {
  (void)w;(void)h;
  bool split=controls || (FzeroLocalEnabled()&&!FzeroOnlineEnabled());
  double ratio=viewport.aspect;
  if(split && local_players<=2)ratio/=2;
  *out=SnesDisplayAspect_FitViewport(ratio,dw,dh);
}
static int event(const SDL_Event *ev) {
  if(ev->type==SDL_KEYDOWN && !ev->key.repeat && (SNESRECOMP_SDL_EVENT_MOD(*ev)&KMOD_CTRL) &&
      (SNESRECOMP_SDL_EVENT_KEY(*ev)==SDLK_F6 || SNESRECOMP_SDL_EVENT_KEY(*ev)==SDLK_F7)) {
    if(FzeroNetplayRequested())return 1;
    if(SNESRECOMP_SDL_EVENT_KEY(*ev)==SDLK_F6) {
      if(!g_video.enhanced){g_video.enhanced=true;g_video.aspect=FZERO_ASPECT_16_9;}
      else if(g_video.aspect==FZERO_ASPECT_FIT)g_video.enhanced=false;
      else g_video.aspect++;
    } else {
      static const unsigned rates[]={0,60,90,120,144,165,240,360};g_video.fps_enabled=true;
      for(unsigned i=0;i<8;++i)if(g_video.fps==rates[i]){g_video.fps=rates[(i+1)%8];break;}
    }
    if(!FzeroVideoSave(&g_video,kVideoConfig))fprintf(stderr,"Unable to save video settings\n");
    snesrecomp_desktop_request_clock_reset();return 1;
  }
  if(controls) {
    FzeroLocalControlsEvent(controls,ev);
    if(ev->type==SDL_KEYDOWN && SNESRECOMP_SDL_EVENT_KEY(*ev)==SDLK_ESCAPE) {FzeroLocalControlsBack(controls);return 1;}
  }
  return 0;
}
static int pause_state(int paused) {
  int desired=paused;
#ifdef __ANDROID__
  int running=1;FzeroAndroidCommands(&running,&desired);
  if(!running)snesrecomp_request_exit();
#endif
  if(controls || FzeroOnlineEnabled())desired=0;
  return desired!=paused;
}
static void after(const SnesDesktopHostFrameStats *st) {
  (void)st;
  if(g_fail || !FzeroLastLleResult())Die("F-Zero runtime execution failed");
}
bool FzeroHostInputs(uint32_t *word) {
  if(preparing_course || !snesrecomp_host_frame_is_live())return true;
#ifdef __ANDROID__
  *word|=FzeroAndroidInput();
#endif
  if(!FzeroOnlineEnabled() && !controls && !FzeroCaptureReplayActive() && FzeroVsMenuRequested()) {
    FzeroCaptureStop();title_picker=true;FzeroSetMenuAudioOnly(true);
    controls=FzeroLocalControlsCreate(local_config,false);
    if(!controls)Die("Cannot create VS selection");
  }
  if(controls) {
    uint16_t pads[FZERO_MAX_PLAYERS]={*word&4095,(*word>>12)&4095,RtlGetPadState(2),RtlGetPadState(3)};
    unsigned connected=0;
    for(unsigned i=0;i<FZERO_MAX_PLAYERS;++i)if(RtlGetPadConnected((int)i))connected|=1u<<i;
    unsigned action=FzeroLocalControlsUpdatePads(controls,pads,connected);
    if(action&FZERO_LOCAL_MAIN) {
      FzeroSetMenuAudioOnly(false);
      RtlApuLock();
      if(!title_picker && !FzeroLocalModeReturn())Die("Cannot return to the title");
      RtlApuUnlock();
      title_picker=false;FzeroLocalControlsDestroy(controls);controls=NULL;
      (void)begin_capture();
      *word=0;return true;
    }
    if(action&FZERO_LOCAL_CHANGE) {
      FzeroCaptureStop();RtlApuLock();
      if(!FzeroLocalModeSetup()) {RtlReset(1);FzeroGameInfo()->session_reset();}
      if(!FzeroLocalConfigure(FzeroLocalControlsConfig(controls)))Die("Cannot change race");
      FzeroLocalControlsReopen(controls);RtlApuUnlock();
    }
    if(action&FZERO_LOCAL_START) {
      FzeroSetMenuAudioOnly(false);
      RtlApuLock();
      FzeroVersusConfig chosen=FzeroLocalControlsConfig(controls),loaded=FzeroLocalConfig();
      bool ok=title_picker?FzeroLocalModeEnter(chosen):
          (FzeroLocalSession() && !memcmp(&chosen,&loaded,sizeof(chosen))) || FzeroLocalConfigure(chosen);
      if(!ok)Die("Cannot start selected VS race");title_picker=false;
      prepare_course();RtlApuUnlock();
      debug_server_set_ram(g_snes->ram,0x20000);
      (void)begin_capture();
    }
    local_players=FzeroVersusPlayers(FzeroLocalControlsConfig(controls));
    FzeroLocalControlsInputs(controls,pads);
    for(unsigned i=2;i<FZERO_MAX_PLAYERS;++i)RtlSetPadState((int)i,pads[i]);
    *word=(pads[0]&4095)|((uint32_t)(pads[1]&4095)<<12)|(*word&0xc0000000u);
    if(FzeroLocalControlsSetup(controls)) {
      FzeroSetMenuAudioOnly(title_picker);
      if(!title_picker) {
        RtlApuLock();FzeroVersusConfig chosen=FzeroLocalControlsConfig(controls),loaded=FzeroLocalConfig();
        if(memcmp(&chosen,&loaded,sizeof(chosen))) {
          if(!FzeroLocalModeSetup()) {RtlReset(1);FzeroGameInfo()->session_reset();}
          if(!FzeroLocalConfigure(chosen))Die("Cannot prepare selected course");
        }
        prepare_course();RtlApuUnlock();
      }
      *word=0;return title_picker;
    }
  }
  if(FzeroCaptureReplayActive()) {
    int status=FzeroCaptureReplayNext(word,&viewport);
    if(status<0)Die("Diagnostic replay diverged");
    if(!status) {snesrecomp_request_exit();return false;}
    FzeroSetViewport(viewport);
  }
  FzeroCaptureBefore(*word,viewport);return true;
}
void FzeroHostRasterDone(void) {
  if(!snesrecomp_host_frame_is_live())return;
  if(controls && FzeroLocalControlsSetup(controls))return;
  FzeroMsuUpdate();FzeroCalloutsUpdate();FzeroCaptureAfter();FzeroNetplayObserve();
  if(FzeroCaptureReplayFailed()) {snesrecomp_request_exit();}
}
static void publish(uint8_t *field,unsigned frame) {(void)frame;FzeroHostPublishField(field);}
static int quick_state_allowed(void) {return !FzeroLocalEnabled();}
int main(int argc,char **argv) {
  static const char *const quick_labels[]={"Quick save","Quick load"};
  static const SnesConfigBinding bindings[]={
    {"Sound","Msu1Enabled",SNES_CONFIG_BOOL,&music_enabled},
    {"SaveStates","QuickSaveKey",SNES_CONFIG_INT,&g_config.input_action_key[0]},
    {"SaveStates","QuickLoadKey",SNES_CONFIG_INT,&g_config.input_action_key[1]},
    {"SaveStates","QuickSavePad",SNES_CONFIG_INT,&g_config.input_action_pad[0]},
    {"SaveStates","QuickLoadPad",SNES_CONFIG_INT,&g_config.input_action_pad[1]},
  };
  ConfigSetBindings(bindings,5);
#ifdef __ANDROID__
  FzeroAndroidPrepare();
#endif
  int kept=1;
  for(int i=1;i<argc;++i) {
    if(!strcmp(argv[i],"--local-two-player") || !strcmp(argv[i],"--local-2p"))force_local=true;
    else if(!strcmp(argv[i],"--players") || !strcmp(argv[i],"--course") ||
        (!strncmp(argv[i],"--p",3) && argv[i][3]>='1' && argv[i][3]<='4' && !strcmp(argv[i]+4,"-machine"))) {
      const char *option=argv[i];
      if(i+1>=argc){fprintf(stderr,"%s requires a number\n",option);return 2;}
      char *end;unsigned long value=strtoul(argv[++i],&end,10);
      if(!argv[i][0] || *end){fprintf(stderr,"Invalid value for %s\n",option);return 2;}
      if(!strcmp(option,"--players")) {
        if(value<2 || value>4){fprintf(stderr,"Choose 2, 3 or 4 players\n");return 2;}
        explicit_players=true;force_local=true;local_config.player_count=(uint8_t)value;
      } else if(!strcmp(option,"--course")) {
        if(value>=UINT16_MAX){fprintf(stderr,"Invalid course\n");return 2;}local_config.course=(uint16_t)value;
      } else {
        if(value>=FZERO_MACHINE_COUNT){fprintf(stderr,"Invalid machine\n");return 2;}
        local_config.machine[option[3]-'1']=(uint8_t)value;
      }
    } else if(!strcmp(argv[i],"--profile-mode7") || !strcmp(argv[i],"--compare-mode7")) {
      fprintf(stderr,"The private Mode 7 profiling modes are retired. Use Diagnostics in Mods for a gameplay report.\n");return 2;
    }
    else if(!strcmp(argv[i],"--stock"))force_stock=true;
    else argv[kept++]=argv[i];
  }
  argc=kept;argv[argc]=NULL;
  const SnesDesktopHostGame game={
    .default_config_ini=default_config,
    .input_action_labels=quick_labels,.input_action_count=2,.quick_state_actions=1,.quick_state_allowed=quick_state_allowed,
    .display_name="F-Zero Forever",.window_title="F-Zero Forever",.launcher_title="F-Zero Forever",
    .region="USA",.rom_file=SNESRECOMP_ROM_FILE,.expected_sha256_hex=SNESRECOMP_ROM_EXPECTED_SHA256,
    .expected_crc32_hex=SNESRECOMP_ROM_EXPECTED_CRC32,.game_id=SNESRECOMP_ROM_GAME_ID,
    .build_version=SNESRECOMP_BUILD_VERSION,.game_info=FzeroGameInfo(),.num_players=4,
    .env_prefix="FZERO",.sram_path="saves/save.srm",.debug_port=4377,
    .present_hd=1,.run_ahead_unsupported=1,.frame_blend_unsupported=1,
    .shader_supported=1,.msu1_supported=1,.rewind_settings=1,.old_rewind_key="R",
    .after_config=configure,.mods_provider=mods,.configure_launcher_settings=launcher,.launcher_closed=launcher_closed,
    .host_observation_enabled=FzeroHostObservationEnabled,.host_observation=FzeroHostObserve,
    .netplay_peer_timeout_ms=10000,
#ifndef __ANDROID__
    .prepare_content=prepare_content,.content_preparation_label="Preparing courses",
    .content_preparation_reports_progress=1,
#endif
    .prepare_rom=prepare_rom,.select_game_info=select_game,.on_machine_ready=ready,.on_reset=reset,.on_shutdown=stop,
    .create_spc_player=create_spc,.before_run_frame=before,.after_run_frame=after,
    .prepare_frame=prepare,.begin_sim_frame=begin_raster,.present_frame=present,
    .compute_viewport=geometry,.presentation_hz=presentation_hz,.hd_frame=FzeroGpuHdFrame,
    .handle_event=event,.poll_pause=pause_state,.publish_native_field=publish,
#if !defined(__ANDROID__) && !SNESRECOMP_SDL_GLES2_ONLY
    .render_hd_surface=FzeroHdLayoutCompose,.hd_presented=hd_presented,
#endif
#if defined(SNES_HAS_LOBBY_CLIENT)
    .lobby_options=FzeroLobbyOptions,.configure_netplay=FzeroNetplayConfigure,.netplay_ready=FzeroNetplayReady,
#endif
  };
  return snesrecomp_desktop_main(&game,argc,argv);
}
