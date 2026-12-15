/* F-Zero match rules and deterministic profile; transport/lobby lives in the engine. */
#include "fzero_netplay.h"
#include "fzero_netplay_mods.h"
#include "fzero_capture.h"
#include "fzero_build.h"
#include "program_sources.h"
#include "fzero_runtime.h"
#include "fzero_tracks.h"
#include "common_rtl.h"
#include "desktop/host_api.h"
#include "netplay/snes_netplay.h"
#include "netplay/snes_netplay_rb.h"
#include "netplay/snes_state_digest.h"
#include "netplay/snes_host_lobby.h"
#include "recomp_netplay_host.h"
#include "crc32.h"
#include "diagnostics/trace_writer.h"
#include "desktop/sdl_compat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(SNES_HAS_LOBBY_CLIENT)
static bool requested,from_lobby;
static unsigned aspect=1;
static SnesNetplayConfig configuration;
static char identity[512],base_identity[400];
static SnesTraceWriter *trace;
void FzeroNetplayModeChanged(int active) {FzeroNetplayModsMode(active!=0);}
bool FzeroNetplayRequested(void) {return requested;}
static int validate_launch(void *ctx,const RecompLauncherCNetplayLaunch *l) {
  (void)ctx;
  if(l->is_spectator || l->host_spectates || l->player_count<2 || l->player_count>4 ||
      l->max_slots<l->player_count || l->max_slots>4 || l->session_variant<0 || l->session_variant>2 || !l->rollback) {
    recomp_netplay_host_set_runtime_error("F-Zero requires 2-4 players and rollback");return 0;
  }
  return 1;
}
static void fill_caps(void *ctx,const RecompLauncherCSettings *settings,RNetLobbyMatchCaps *caps) {
  (void)ctx;(void)settings;caps->rollback=1;caps->input_delay=2;
}
static void configure_hooks(RecompNetplayHostHooks *h) {
  static char lobby_version[32];
  snprintf(lobby_version,sizeof(lobby_version),"fzero-vs12-%.20s",FZERO_REPLAY_BUILD_ID);
  h->game_version=lobby_version;h->default_lobby_name="F-Zero Forever VS";
  h->lan_registry_path="fzero-netplay-lan.txt";
  static const RecompNetplaySessionVariant variants[]={{0,"4:3"},{1,"16:9"},{2,"21:9"}};
  h->max_players=h->netplay_max_players=h->lan_max_players=4;
  h->slot_policy=RECOMP_NETPLAY_SLOTS_HOST_FIRST;h->input_player=RECOMP_NETPLAY_INPUT_AUTO;
  h->session_variants=variants;h->session_variant_count=3;h->default_session_variant=1;
  h->session_variant_title="Viewport";h->launch_prepare=validate_launch;h->fill_match_caps=fill_caps;
}
const SnesHostLobbyOpts *FzeroLobbyOptions(void) {
  static const SnesHostLobbyOpts options={.max_players=4,.rematch_set_ready=1,
      .configure_hooks=configure_hooks,.no_spectators=1,.no_automatch=1};
  return &options;
}
int FzeroNetplayConfigure(SnesNetplayConfig *cfg,int lobby,int variant,char *reason,size_t cap) {
  requested=true;from_lobby=lobby!=0;aspect=from_lobby?(unsigned)variant:1;
  const char *choice=getenv("FZERO_NET_ASPECT");if(!from_lobby && choice)aspect=(unsigned)strtoul(choice,NULL,10);
  if(aspect>2 || cfg->local_slot<0 || cfg->local_slot>=cfg->slot_count || cfg->slot_count<2 ||
      cfg->slot_count>4 || cfg->spectator || !cfg->rollback) {
    snprintf(reason,cap,"F-Zero requires 2-4 players, rollback and a supported viewport");return 0;
  }
  if(!from_lobby && cfg->slot_count>2 && cfg->local_slot==0) {cfg->transport_host=1;cfg->peer_hostport[0]=0;}
  cfg->input_delay=cfg->input_delay<2?2:cfg->input_delay;
  configuration=*cfg;FzeroNetplayModsMode(true);return 1;
}
static uint32_t hash(const void *p,size_t n) {return crc32_final(crc32_update(CRC32_INIT,p,n));}
static int check_set(const char *want,char *reason,uint32_t capacity) {
  if(want && !strcmp(want,identity))return 0;
  snprintf(reason,capacity,"F-Zero build, course catalog, viewport or execution profile differs. Match the host's build and enabled course packs.");
  return 1;
}
static void profile_settled(uint32_t profile,uint32_t transcript) {
  snprintf(identity,sizeof(identity),"%s;startup=%u:%08x",base_identity,(unsigned)profile,(unsigned)transcript);
  snes_netplay_rb_set_identity(hash(FZERO_REPLAY_BUILD_ID,64),hash(identity,strlen(identity)));
  snes_netplay_rb_set_modset(identity,check_set,NULL);
}
static uint32_t game_digest(void) {
  static uint8_t *image;static size_t capacity;
  size_t n=FzeroLocalSaveSize();if(capacity<n) {free(image);image=malloc(n);capacity=image?n:0;}
  uint8_t online[FZERO_ONLINE_STATE_SIZE];FzeroOnlineSave(online);
  uint32_t crc=crc32_update(CRC32_INIT,online,sizeof(online));
  if(image && FzeroLocalSave(image,n))crc=crc32_update(crc,image,n);
  else abort(); /* Never silently exclude authoritative state on allocation failure. */
  return crc32_final(crc);
}
static void trace_frame(void) {
  if(!trace)return;
  const FzeroOnlineState *s=FzeroOnlineCompleted();
  const FzeroVersusSnapshot *r=FzeroVersusCompleted(FzeroLocalSession());char row[640];
  unsigned traffic=0;if(r)for(unsigned i=0;i<FZERO_TRAFFIC_COUNT;++i)traffic+=r->traffic[i].active!=0;
  int n=snprintf(row,sizeof(row),"%llu,%08x,%u,%u,%u,%u,%llu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
      (unsigned long long)s->tick,(unsigned)game_digest(),s->phase,s->config.course,
      s->config.machine[0],s->config.machine[1],(unsigned long long)(r?r->race_tick:0),
      r?r->racers[0].actor.x:0,r?r->racers[0].actor.y:0,r?r->racers[1].actor.x:0,r?r->racers[1].actor.y:0,
      r?r->phase:0,r?r->racers[0].completed_laps:0,r?r->racers[1].completed_laps:0,
      r?r->racers[0].status:0,r?r->racers[1].status:0,r?r->winner:0,r?r->pause:0,FzeroLocalMenuOwner(),g_ram[0x46],
      traffic,r?r->traffic[0].actor.x:0,r?r->traffic[0].actor.y:0,
      s->config.player_count,s->config.machine[2],s->config.machine[3],
      r?r->racers[2].actor.x:0,r?r->racers[2].actor.y:0,r?r->racers[3].actor.x:0,r?r->racers[3].actor.y:0,
      r?r->racers[2].completed_laps:0,r?r->racers[3].completed_laps:0,
      r?r->racers[2].status:0,r?r->racers[3].status:0,s->ready);
  if(n>0 && n<(int)sizeof(row))SnesTraceWriterWrite(trace,row,(size_t)n);
}

int FzeroNetplayReady(char *reason,size_t cap) {
  if(!requested)return 1;
  const char *native=snes_program_sources_fingerprint();
  if(!native || !*native) {
    snprintf(reason,cap,"The game is not ready to start a match yet.");return 0;
  }
  if(configuration.slot_count>2)RtlSetMultitap(1,1);
  FzeroOnlineBeginPlayers(aspect,(unsigned)configuration.local_slot,(unsigned)configuration.slot_count);
  /* Rollback takes a full state digest before the title screen. Initialize
   * the same versus state used by the course loader before that first save. */
  if(!FzeroLocalConfigure(FzeroOnlineCompleted()->config)) {
    FzeroOnlineEnd();
    snprintf(reason,cap,"Could not prepare the online race.");
    return 0;
  }
  uint8_t content[32]={0};if(FzeroTracksStateActive())memcpy(content,FzeroTracksActiveHash(),32);
  char hex[65];for(unsigned i=0;i<32;++i)snprintf(hex+i*2,3,"%02x",content[i]);
  snprintf(base_identity,sizeof(base_identity),"fzero-vs12;build=%s;catalog=%s;portable-scalar-v1;aspect=%u;players=%u;native=%s",
      FZERO_REPLAY_BUILD_ID,hex,aspect,(unsigned)configuration.slot_count,native);
  const char *fixture=getenv("FZERO_TEST_ONLINE_FIXTURE");
  if(fixture && *fixture) {
    if(strcmp(fixture,"teleport") && strcmp(fixture,"crash"))return false;
    size_t end=strlen(base_identity);
    snprintf(base_identity+end,sizeof(base_identity)-end,";qa=%s",fixture);
  }
  snprintf(identity,sizeof(identity),"%s;startup=pending",base_identity);
  uint32_t cpu=(SDL_HasSSE2()?1u:0)|(SDL_HasSSE41()?2u:0)|(SDL_HasAVX2()?4u:0)|(SDL_HasNEON()?8u:0);
  unsigned architecture=0;
#if defined(__x86_64__) || defined(_M_X64)
  architecture=1;
#elif defined(__aarch64__) || defined(_M_ARM64)
  architecture=2;
#elif defined(__i386__) || defined(_M_IX86)
  architecture=3;
#endif
  /* No direct assembly/SIMD race backend is enabled. Renderer capabilities
   * are presentation-only; CPU features above are actual runtime queries. */
  snes_netplay_set_profile_caps(0xf2060001u,cpu,1,1,architecture,profile_settled);
  snes_state_digest_set_extra(game_digest);
  const char *stem=getenv("FZERO_TEST_NET_TRACE");
  if(stem && *stem)trace=SnesTraceWriterOpen(stem,"tick,hash,phase,course,p1,p2,race,x1,y1,x2,y2,stage,lap1,lap2,status1,status2,winner,pause,menu,music,npcs,npc0x,npc0y,players,p3,p4,x3,y3,x4,y4,lap3,lap4,status3,status4,ready\n",16*1024*1024,2);
  /* RtlEnsureSaveDir creates one level; install the isolated namespace's
   * parents on a fresh extraction before any shared save operation. */
  RtlSetSaveRoot("saves");RtlEnsureSaveDir();
  RtlSetSaveRoot("saves/netplay");RtlEnsureSaveDir();
  RtlSetSaveRoot("saves/netplay/fzero");RtlSetQuickSaveRoot("saves/netplay/fzero");RtlEnsureSaveDir();
  return 1;
}FzeroViewport FzeroNetplayViewport(const FzeroVideoSettings *s,int width,int height) {
  if(!FzeroOnlineEnabled())return FzeroCalculateViewport(s,width,height);
  FzeroVideoSettings fixed=*s;fixed.enhanced=true;fixed.aspect=(FzeroAspect)aspect;
  return FzeroCalculateViewport(&fixed,width,height);
}
void FzeroNetplayObserve(void) {
  if(!FzeroOnlineEnabled())return;
  trace_frame();
  const FzeroOnlineState *state=FzeroOnlineCompleted();
  if(state->phase==FZERO_ONLINE_EXIT && state->tick-state->exit_tick>snes_netplay_rb_confirmed_remaining()) {
    if(from_lobby)snes_netplay_request_return_to_lobby();
    snesrecomp_request_exit();
  }
}
void FzeroNetplayStop(void) {
  const char *error=SnesTraceWriterClose(trace);trace=NULL;
  if(error)fprintf(stderr,"[fzero-netplay] Trace incomplete: %s\n",error);
  snes_state_digest_set_extra(NULL);snes_netplay_set_profile_caps(0,0,0,0,0,NULL);
  FzeroOnlineEnd();requested=false;
}

#else
void FzeroNetplayModeChanged(int active) {(void)active;}
bool FzeroNetplayRequested(void) {return false;}
const SnesHostLobbyOpts *FzeroLobbyOptions(void) {return NULL;}
int FzeroNetplayConfigure(SnesNetplayConfig *c,int l,int v,char *r,size_t n) {
  (void)c;(void)l;(void)v;(void)r;(void)n;return 0;
}
int FzeroNetplayReady(char *reason,size_t cap) {(void)reason;(void)cap;return 0;}
FzeroViewport FzeroNetplayViewport(const FzeroVideoSettings *settings,int width,int height) {
  return FzeroCalculateViewport(settings,width,height);
}
void FzeroNetplayObserve(void) {}
void FzeroNetplayStop(void) {}
#endif
