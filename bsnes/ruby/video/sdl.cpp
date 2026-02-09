#include <sys/ipc.h>
#include <sys/shm.h>
#include <X11/extensions/Xv.h>
#include <X11/extensions/Xvlib.h>
#include <X11/extensions/XShm.h>
#include <SDL3/SDL.h>

namespace ruby {

class pVideoSDL {
public:
  Display *display;
  SDL_Window *window;
  SDL_Surface *screen, *buffer;
  unsigned iwidth, iheight;
  int lastWidth, lastHeight;

  struct {
    uintptr_t handle;

    unsigned width;
    unsigned height;
  } settings;

  bool cap(const string& name) {
    if(name == Video::Handle) return true;
    return false;
  }

  any get(const string& name) {
    if(name == Video::Handle) return settings.handle;
    return false;
  }

  bool set(const string& name, const any& value) {
    if(name == Video::Handle) {
      settings.handle = any_cast<uintptr_t>(value);
      return true;
    }

    return false;
  }

  void resize(unsigned width, unsigned height) {
    //fprintf(stderr, "Resize to: %d/%d\n", width, height);
    if(iwidth >= width && iheight >= height) return;

    iwidth  = max(width,  iwidth);
    iheight = max(height, iheight);

    if(buffer) SDL_DestroySurface(buffer);
    buffer = SDL_CreateSurface(
      iwidth, iheight,
      SDL_GetPixelFormatForMasks(32,
      0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000)
    );
    clear();
  }

  bool lock(uint32_t *&data, unsigned &pitch, unsigned width, unsigned height) {
    if(width != settings.width || height != settings.height) {
      resize(settings.width = width, settings.height = height);
    }

    if(SDL_MUSTLOCK(buffer)) SDL_LockSurface(buffer);
    pitch = buffer->pitch;
    return data = (uint32_t*)buffer->pixels;
  }

  void unlock() {
    if(SDL_MUSTLOCK(buffer)) SDL_UnlockSurface(buffer);
  }

  void clear() {
    if(SDL_MUSTLOCK(buffer)) SDL_LockSurface(buffer);
    for(unsigned y = 0; y < iheight; y++) {
      uint32_t *data = (uint32_t*)buffer->pixels + y * (buffer->pitch >> 2);
      for(unsigned x = 0; x < iwidth; x++) *data++ = 0xff000000;
    }
    if(SDL_MUSTLOCK(buffer)) SDL_UnlockSurface(buffer);
    refresh();
  }

  void refresh() {
    //ruby input is X8R8G8B8, top 8-bits are ignored.
    //as SDL forces us to use a 32-bit buffer, we must set alpha to 255 (full opacity)
    //to prevent blending against the window beneath when X window visual is 32-bits.
    if(SDL_MUSTLOCK(buffer)) SDL_LockSurface(buffer);
    for(unsigned y = 0; y < settings.height; y++) {
      uint32_t *data = (uint32_t*)buffer->pixels + y * (buffer->pitch >> 2);
      for(unsigned x = 0; x < settings.width; x++) *data++ |= 0xff000000;
    }
    if(SDL_MUSTLOCK(buffer)) SDL_UnlockSurface(buffer);

    XWindowAttributes attributes;
    XGetWindowAttributes(display, settings.handle, &attributes);

    if (lastWidth != attributes.width || lastHeight != attributes.height) {
      initScreen();
      lastWidth = attributes.width;
      lastHeight = attributes.height;
    }

    SDL_Rect src, dest;

    src.x = 0;
    src.y = 0;
    src.w = settings.width;
    src.h = settings.height;

    dest.x = 0;
    dest.y = 0;
    dest.w = attributes.width;
    dest.h = attributes.height;

    //fprintf(stderr, "src  w/h: %d/%d\n", settings.width, settings.height);
    //fprintf(stderr, "dest w/h: %d/%d\n", attributes.width, attributes.height);
    bool result = false;
    result = SDL_StretchSurface(buffer, &src, screen, &dest, SDL_SCALEMODE_NEAREST);
    if (!result) {
      fprintf(stderr, "StretchSurface: %s\n", SDL_GetError());
    }
    else {
      result = SDL_UpdateWindowSurface(window);
      if (!result) {
        fprintf(stderr, "Window: %s\n", SDL_GetError());
      }
    }
  }

  void initScreen() {
    // fprintf(stderr, "initScreen\n");
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X11_WINDOW_NUMBER, (long int)settings.handle);
    window = SDL_CreateWindowWithProperties(props);
    if (window == NULL) {
        fprintf(stderr, "%s\n", SDL_GetError());
    }
    screen = SDL_GetWindowSurface(window);
    if (screen == NULL) {
        fprintf(stderr, "%s\n", SDL_GetError());
    }
  }

  bool init() {
    display = XOpenDisplay(0);

    bool result = SDL_Init(SDL_INIT_VIDEO);
    if (!result) {
      fprintf(stderr, "Init Video failure: %s\n", SDL_GetError());
      return false;
    }
    
    bool success = false;
    success = SDL_DisableScreenSaver();
    if (!success) {
      fprintf(stderr, "Disable Screen Saver: %s\n", SDL_GetError());
    }

    initScreen();

    lastWidth = 0;
    lastHeight = 0;

    buffer  = 0;
    iwidth  = 0;
    iheight = 0;
    resize(settings.width = 256, settings.height = 256);

    return true;
  }

  void term() {
    XCloseDisplay(display);
    SDL_DestroySurface(buffer);
    SDL_DestroyWindow(window);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
  }

  pVideoSDL() {
    settings.handle = 0;
  }
};

DeclareVideo(SDL)

};
