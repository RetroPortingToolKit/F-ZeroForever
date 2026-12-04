/* F-Zero's 2x2 camera layout; shared host owns window, sampler and filters. */
#include "desktop/hd_gpu.h"
#include "fzero_runtime.h"
#include "fzero_versus.h"
#include <stdlib.h>
#include <string.h>
#if !defined(__ANDROID__) && !SNESRECOMP_SDL_GLES2_ONLY
#include "gl_core_3_1.h"
#include "glsl_shader.h"
typedef struct FzeroHdLayout {
  SnesHdGpu *hd_gpu;
  GlTextureWithSize hd_grid;
  uint hd_grid_draw,hd_grid_read;
  unsigned hd_requested_scale,hd_effective_scale;
  bool visible_samples,hd_visible_samples;
} FzeroHdLayout;
static FzeroHdLayout layout;
static bool fzero_hd_layout_grid(FzeroHdLayout *glr,unsigned logical_width,
    unsigned display_width,unsigned display_height,GlTextureWithSize *output) {
  unsigned players=FzeroGpuHdGridCount();
  if(players<3 || players>FZERO_MAX_PLAYERS || !display_width || !display_height)return false;
  const bool visible=glr->visible_samples && !getenv("FZERO_HD_FULL_TARGET");
  unsigned width=display_width,height=display_height,scale=glr->hd_requested_scale;
  const size_t budget=(size_t)512*1024*1024;
  GLint max_texture;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max_texture);
  if(!visible) {
    SnesHdView view;unsigned w,h;
    if(!SnesHdFrameView(FzeroGpuHdGridFrame(0),&view) ||
        !SnesHdGpuAdmit(glr->hd_gpu,view.width,view.height,scale,budget,&w,&h))return false;
    width=w*2;height=h*2;
  }
  while(width>(unsigned)max_texture || height>(unsigned)max_texture ||
      (uint64_t)width*height*4>budget) {width/=2;height/=2;}
  if(width<2 || height<2)return false;
  GLint draw,read,active,binding,unpack,pack;GLboolean mask[4];GLfloat clear[4];
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
  glGetIntegerv(GL_ACTIVE_TEXTURE,&active);glActiveTexture(GL_TEXTURE0);
  glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
  glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpack);glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
  glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&pack);glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
  GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST),srgb=glIsEnabled(GL_FRAMEBUFFER_SRGB);
  glGetBooleanv(GL_COLOR_WRITEMASK,mask);glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
  if(!glr->hd_grid.gl_texture)glGenTextures(1,&glr->hd_grid.gl_texture);
  if(!glr->hd_grid_draw)glGenFramebuffers(1,&glr->hd_grid_draw);
  if(!glr->hd_grid_read)glGenFramebuffers(1,&glr->hd_grid_read);
  glBindTexture(GL_TEXTURE_2D,glr->hd_grid.gl_texture);
  if(glr->hd_grid.width!=width || glr->hd_grid.height!=height) {
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
    glr->hd_grid.width=(uint16)width;glr->hd_grid.height=(uint16)height;
  }
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER,glr->hd_grid_draw);
  glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,glr->hd_grid.gl_texture,0);
  bool ok=glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
  glDisable(GL_SCISSOR_TEST);glDisable(GL_FRAMEBUFFER_SRGB);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
  glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
  for(unsigned p=0;p<players && ok;++p) {
    unsigned x0=p%2*(width/2),x1=p%2?width:width/2;
    unsigned y0=p/2*(height/2),y1=p/2?height:height/2;
    SnesHdGpuImage image;const SnesHdFrame *jobs=FzeroGpuHdGridFrame(p);
    ok=SnesHdGpuRender(glr->hd_gpu,jobs,scale,x1-x0,y1-y0,true,budget,NULL,0,NULL,0,&image);
    if(!ok) {ok=false;break;}
    glBindFramebuffer(GL_READ_FRAMEBUFFER,glr->hd_grid_read);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,image.texture,0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    ok=glCheckFramebufferStatus(GL_READ_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    glBlitFramebuffer(0,0,image.width,image.height,x0,y0,x1,y1,GL_COLOR_BUFFER_BIT,GL_NEAREST);

  }


  ok=ok && glGetError()==GL_NO_ERROR;
  glBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)draw);
  if(scissor)glEnable(GL_SCISSOR_TEST);if(srgb)glEnable(GL_FRAMEBUFFER_SRGB);
  glColorMask(mask[0],mask[1],mask[2],mask[3]);glClearColor(clear[0],clear[1],clear[2],clear[3]);
  glBindTexture(GL_TEXTURE_2D,(GLuint)binding);glActiveTexture((GLenum)active);
  glBindBuffer(GL_PIXEL_UNPACK_BUFFER,(GLuint)unpack);glBindBuffer(GL_PIXEL_PACK_BUFFER,(GLuint)pack);
  if(!ok)return false;
  glr->hd_visible_samples=visible;
  glr->hd_effective_scale=visible?scale:width/logical_width;
  *output=glr->hd_grid;return true;
}


int FzeroHdLayoutCompose(SnesHdGpu *gpu,unsigned scale,unsigned width,unsigned height,
    int visible_samples,SnesHdGpuImage *out) {
  if(!gpu || !out || !SnesHdGpuSupportsAffine(gpu) || !SnesHdGpuAffineExact(gpu))return 0;
  layout.hd_gpu=gpu;layout.hd_requested_scale=scale;layout.visible_samples=visible_samples!=0;
  GlTextureWithSize image;
  if(!fzero_hd_layout_grid(&layout,(unsigned)FzeroFrameWidth(),width,height,&image))return 0;
  *out=(SnesHdGpuImage){image.gl_texture,image.width,image.height,layout.hd_visible_samples};return 1;
}
void FzeroHdLayoutShutdown(void) {
  if(layout.hd_grid.gl_texture)glDeleteTextures(1,&layout.hd_grid.gl_texture);
  if(layout.hd_grid_draw)glDeleteFramebuffers(1,&layout.hd_grid_draw);
  if(layout.hd_grid_read)glDeleteFramebuffers(1,&layout.hd_grid_read);
  memset(&layout,0,sizeof(layout));
}
#else
int FzeroHdLayoutCompose(SnesHdGpu *gpu,unsigned scale,unsigned width,unsigned height,
    int visible_samples,SnesHdGpuImage *out) {
  (void)gpu;(void)scale;(void)width;(void)height;(void)visible_samples;(void)out;return 0;
}
void FzeroHdLayoutShutdown(void) {}
#endif
