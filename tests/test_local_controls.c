#include "fzero_local_controls.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"%d: %s \n",__LINE__,#x);exit(1);}}while(0)
/* Real shared core and virtual devices; no guest/assets/speaker output. */
static FzeroVersus *race;
FzeroVersus *FzeroLocalSession(void) {return race;}
const FzeroNativeUi *FzeroLocalUi(void) {return NULL;}
static FzeroVersusConfig loaded={0,{0,1},2};
FzeroVersusConfig FzeroLocalConfig(void) {return race?FzeroVersusCompleted(race)->config:loaded;}
void FzeroLocalResetViews(void) {}
static bool imported_fixture;
unsigned FzeroLocalCupCount(void) {return imported_fixture?4:3;}
unsigned FzeroLocalCourseCount(unsigned cup) {return cup<3?5:cup==3 && imported_fixture?2:0;}
unsigned FzeroLocalCourseId(unsigned cup,unsigned order) {return cup*5+order;}
bool FzeroLocalCourseLocation(unsigned id,unsigned *cup,unsigned *order) {
  if(id>=(imported_fixture?17u:15u))return false;if(cup)*cup=id/5;if(order)*order=id%5;return true;
}
const char *FzeroLocalCupName(unsigned cup) {return cup==0?"KNIGHT LEAGUE":cup==1?"QUEEN LEAGUE":"KING LEAGUE";}
const char *FzeroLocalCourseName(unsigned id) {return FzeroUiCourseName(id);}
static unsigned selection;
static unsigned menu_owner;
unsigned FzeroLocalMenuOwner(void) {return menu_owner;}
void FzeroLocalSetMenuOwner(unsigned n) {menu_owner=n;selection=0;}
bool FzeroLocalMenuReady(void) {return true;}
unsigned FzeroLocalMenuSelection(void) {return selection;}
void FzeroLocalSetMenuSelection(unsigned n) {selection=n;}
void FzeroLocalControlChanged(void) {}
static unsigned poll(FzeroLocalControls *controls,uint16_t p1,uint16_t p2,unsigned connected) {
  const uint16_t inputs[FZERO_MAX_PLAYERS]={p1,p2,0,0};
  return FzeroLocalControlsUpdatePads(controls,inputs,connected);
}
int main(void) {
  FzeroLocalControls *c=FzeroLocalControlsCreate((FzeroVersusConfig){0,{0,1},2},false);CHECK(c);
  poll(c,0,0,3);
  /* Canonical seats already include the player's shared Controls bindings. */
  poll(c,0x100,0,3);poll(c,0,0,3);CHECK(FzeroLocalControlsPage(c)==FZERO_LOCAL_MACHINES);
  poll(c,0,0x100,3);poll(c,0,0,3);CHECK(FzeroLocalControlsPage(c)==FZERO_LOCAL_CUP);
  poll(c,0,8,3);poll(c,0,0,3);CHECK(FzeroLocalControlsPage(c)==FZERO_LOCAL_COURSE);
  CHECK(poll(c,0,8,3)&FZERO_LOCAL_START);poll(c,0,0,3);
  CHECK(!FzeroLocalControlsSetup(c));
  poll(c,1,2,3);uint16_t inputs[FZERO_MAX_PLAYERS];FzeroLocalControlsInputs(c,inputs);
  CHECK(inputs[0]==1 && inputs[1]==2);
  /* Device loss clears only the disconnected seat; reconnect requires release. */
  poll(c,1,2,2);FzeroLocalControlsInputs(c,inputs);CHECK(inputs[0]==0 && inputs[1]==2);
  poll(c,1,2,3);FzeroLocalControlsInputs(c,inputs);CHECK(inputs[0]==0 && inputs[1]==2);
  poll(c,0,0,3);poll(c,1,2,3);FzeroLocalControlsInputs(c,inputs);CHECK(inputs[0]==1 && inputs[1]==2);
  FzeroLocalControlsLoaded(c);poll(c,1,2,3);FzeroLocalControlsInputs(c,inputs);CHECK(!inputs[0] && !inputs[1]);
  /* Seats three and four reach the race like the first two. */
  loaded=(FzeroVersusConfig){0,{0,1,2,3},4};FzeroLocalControlsLoaded(c);
  const uint16_t idle[FZERO_MAX_PLAYERS]={0},four[FZERO_MAX_PLAYERS]={1,2,4,8};
  FzeroLocalControlsUpdatePads(c,idle,15);FzeroLocalControlsUpdatePads(c,four,15);FzeroLocalControlsInputs(c,inputs);
  CHECK(inputs[0]==1 && inputs[1]==2 && inputs[2]==4 && inputs[3]==8);
  FzeroLocalControlsDestroy(c);puts("canonical local seats, menu, disconnect and load release checked");return 0;
}
