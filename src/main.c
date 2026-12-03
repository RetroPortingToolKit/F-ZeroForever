/* F-Zero content, race selection and composition policy over the shared host. */
#include "desktop/host_main.h"
#include "desktop/host_api.h"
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

static void configure(void) {
  const char *custom=getenv("FZERO_VIDEO_CONFIG");
  if(custom && *custom) kVideoConfig=custom;
  else if(snesrecomp_exe_dir_path("fzero-video.ini",video_path,sizeof(video_path))) kVideoConfig=video_path;
  if(!FzeroVideoLoad(&g_video,kVideoConfig)) fprintf(stderr,"[fzero] Invalid video fields use defaults\n");
  if(force_stock) FzeroVideoStock(&g_video);
  if(force_local)g_video.local_two_player=true;
  local_config.player_count=(uint8_t)g_video.local_players;local_players=g_video.local_players;
  const char *root=getenv("FZERO_TRACK_PACKS");
  if(!FzeroTracksInit(root?root:"mods/track-packs",true)) Die(FzeroTracksError());
}
static const RecompLauncherCModProvider *mods(void) {
  return FzeroModsProvider(&g_video,kVideoConfig,FzeroMsuHasInstalledMusic());
}
static void launcher(RecompLauncherCGameInfo *info,RecompLauncherCSettings *settings) {
  settings->msu1_enabled=music_enabled;
  info->msu1_managed=1;info->managed_music=&soundtrack_provider;
  info->msu1_note="Missing course music uses the original SNES soundtrack.";
  info->custom_content=FzeroContentProvider("mods",".");
  FzeroContentSetChangeCallback(content_changed,settings);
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
static int prepare_rom(uint8_t **rom,size_t *size,const char *path) {
  if(*size==0x80200) {memmove(*rom,*rom+512,*size-512);*size-=512;}
  snprintf(rom_path,sizeof(rom_path),"%s",path);
  local_available=g_video.local_two_player || FzeroNetplayRequested();
  const char *deluxe=getenv("FZERO_DELUXE_DATA");
  if(!deluxe || !*deluxe)deluxe="assets/patches/bs-deluxe-usa.ips";
  const char *music=getenv("SNESRECOMP_MSU1");
  if(!music || !*music || !strcmp(music,"auto"))music=music_enabled?"mods/packs/installed-music":"";
  bool cgp=*music && strcmp(music,"off") && strcmp(music,"0") && !FzeroMsuHasLegacyPatch(music);
  g_video.gameplay.enabled&=~(1u<<FZERO_RULE_MSU);
  if(cgp)g_video.gameplay.enabled|=1u<<FZERO_RULE_MSU;
  if(!(FzeroNetplayRequested()?FzeroMsuConfigureVersus(music,cgp,path):FzeroMsuConfigure(music,cgp,path))) {
    fprintf(stderr,"[fzero-msu1] %s; using SNES music\n",FzeroMsuError());
    (void)FzeroMsuConfigure("",false,path);music="";cgp=false;
    g_video.gameplay.enabled&=~(1u<<FZERO_RULE_MSU);
  }
  if(local_available && !FzeroLocalModeInit(*rom,*size,path,deluxe,music,cgp))return 0;
  FzeroGameplaySettings rules=FzeroNetplayRequested()?(FzeroGameplaySettings){0}:g_video.gameplay;
  FzeroGameplayConfigure(&rules,FzeroNetplayRequested()?false:g_video.bs_deluxe,g_video.bs_tracks);
  size_t stock_size=*size;uint8_t *stock_copy=malloc(stock_size);
  if(!stock_copy)return 0;memcpy(stock_copy,*rom,stock_size);
  if(!FzeroTracksPrepare(rom,size,FzeroNetplayRequested()?false:g_video.bs_deluxe,deluxe)) {
    fprintf(stderr,"[fzero] %s; %s; starting stock\n",FzeroTracksError(),FzeroDeluxeError());
    if(FzeroNetplayRequested()){free(stock_copy);return 0;}
    free(*rom);*rom=stock_copy;*size=stock_size;stock_copy=NULL;
    g_video.bs_deluxe=false;g_video.bs_tracks=false;
    rules=(FzeroGameplaySettings){0};
    g_video.gameplay=rules; /* Session fallback; preserve the saved preferences. */
    FzeroGameplayConfigure(&rules,false,false);
    if(!FzeroTracksPrepare(rom,size,false,deluxe))return 0;
  }
  free(stock_copy);
  return 1;
}
static const RtlGameInfo *select_game(void) {
  return FzeroNetplayRequested()?FzeroLocalGameInfo():FzeroGameInfo();
}
static void ready(void) {
  /* The cartridge's own menus read a standard pad. Native VS consumes all
   * canonical host seats directly; attaching a tap here redirects auto-read
   * to unused banks in cartridges that never select a multitap bank. */
  FzeroVsMenuConfigure(local_available);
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
  FzeroMsuUpdateVersus();FzeroCalloutsUpdate();FzeroCaptureAfter();FzeroNetplayObserve();
  if(FzeroCaptureReplayFailed()) {snesrecomp_request_exit();}
}
static void publish(uint8_t *field,unsigned frame) {(void)frame;FzeroHostPublishField(field);}
int main(int argc,char **argv) {
  static const SnesConfigBinding music_binding={"Sound","Msu1Enabled",SNES_CONFIG_BOOL,&music_enabled};
  ConfigSetBindings(&music_binding,1);
#ifdef __ANDROID__
  FzeroAndroidPrepare();
#endif
  int kept=1;
  for(int i=1;i<argc;++i) {
    if(!strcmp(argv[i],"--local-two-player"))force_local=true;
    else if(!strcmp(argv[i],"--stock"))force_stock=true;
    else argv[kept++]=argv[i];
  }
  argc=kept;argv[argc]=NULL;
  const SnesDesktopHostGame game={
    .display_name="F-Zero Forever",.window_title="F-Zero Forever",.launcher_title="F-Zero Forever",
    .region="USA",.rom_file=SNESRECOMP_ROM_FILE,.expected_sha256_hex=SNESRECOMP_ROM_EXPECTED_SHA256,
    .expected_crc32_hex=SNESRECOMP_ROM_EXPECTED_CRC32,.game_id=SNESRECOMP_ROM_GAME_ID,
    .build_version=SNESRECOMP_BUILD_VERSION,.game_info=FzeroGameInfo(),.num_players=4,
    .env_prefix="FZERO",.sram_path="saves/save.srm",.debug_port=4377,
    .present_hd=1,.run_ahead_unsupported=1,.frame_blend_unsupported=1,
    .shader_supported=1,.msu1_supported=1,.state_menu_hotkeys=1,.rewind_settings=1,
    .after_config=configure,.mods_provider=mods,.configure_launcher_settings=launcher,.launcher_closed=launcher_closed,
    .host_observation_enabled=FzeroHostObservationEnabled,.host_observation=FzeroHostObserve,
    .netplay_peer_timeout_ms=10000,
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
