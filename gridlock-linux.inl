// Included after the game types so the SDL adapter can use the existing
// input, frame pacing, mixer, and loading screen directly.
static constexpr int linuxAudioFrames = 512;

void Audio::cb(void *self, Uint8 *stream, int bytes) {
  auto *audio = static_cast<Audio *>(self);
  auto *out = reinterpret_cast<float *>(stream);
  float left[linuxAudioFrames], right[linuxAudioFrames];
  for (int frames = bytes / (2 * sizeof(float)); frames > 0;) {
    const int n = std::min(frames, linuxAudioFrames);
    audio->Mixer::render(left, right, n);
    for (int i = 0; i < n; i++) {
      *out++ = left[i];
      *out++ = right[i];
    }
    frames -= n;
  }
}

void Audio::start() {
  prepare();
  radio.start(double(time(nullptr) % 90000));
  SDL_AudioSpec wanted{};
  wanted.freq = int(SR);
  wanted.format = AUDIO_F32SYS;
  wanted.channels = 2;
  wanted.samples = linuxAudioFrames;
  wanted.callback = cb;
  wanted.userdata = this;
  // SDL converts the requested mixer format to the device's actual format.
  if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0)
    unit = SDL_OpenAudioDevice(nullptr, 0, &wanted, nullptr, 0);
  if (unit)
    SDL_PauseAudioDevice(unit, 0);
  else
    fprintf(stderr, "Could not open audio output: %s\n", SDL_GetError());
}

void Audio::stop() {
  if (unit) {
    SDL_CloseAudioDevice(unit);
    unit = 0;
  }
  job = SX_N + 3;
  join();
  radio.stop();
}

#ifndef GAME_TEST
namespace {
constexpr int letterCodes[] = {0, 11, 8, 2, 14, 3, 5, 4, 34, 38, 40, 37, 46, 45, 31, 35, 12, 15, 1, 17, 32, 9, 13, 7, 16, 6};

int source(SDL_Scancode key) {
  if (key >= SDL_SCANCODE_A && key <= SDL_SCANCODE_Z) return letterCodes[key - SDL_SCANCODE_A];
  switch (key) {
    case SDL_SCANCODE_UP: return 126;
    case SDL_SCANCODE_DOWN: return 125;
    case SDL_SCANCODE_LEFT: return 123;
    case SDL_SCANCODE_RIGHT: return 124;
    case SDL_SCANCODE_SPACE: return 49;
    case SDL_SCANCODE_ESCAPE: return 53;
    case SDL_SCANCODE_TAB: return 48;
    case SDL_SCANCODE_1: return 18;
    case SDL_SCANCODE_2: return 19;
    case SDL_SCANCODE_3: return 20;
    case SDL_SCANCODE_4: return 21;
    case SDL_SCANCODE_5: return 23;
    case SDL_SCANCODE_RETURN: return 36;
    case SDL_SCANCODE_KP_ENTER: return 76;
    default: return -1;
  }
}

double now() {
  static const auto start = std::chrono::steady_clock::now();
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

struct LinuxWindow {
  SDL_Window *win = nullptr;
  SDL_GLContext ctx = nullptr;
  Held held;
  Pacer pace;
  bool quit = false, ready = false, grabbed = false;
  int pw = 1, ph = 1;
  float scale = 1;

  ~LinuxWindow() {
    if (ctx) SDL_GL_DeleteContext(ctx);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
  }

  void labels() {
    for (int i = 0; i < 26; i++) {
      const auto key = SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(SDL_SCANCODE_A + i));
      ink.label[i] = char(key > 32 && key < 127 ? std::toupper(key) : 'A' + i);
    }
  }

  bool open() {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) return false;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_Rect usable{0, 0, 1280, 800}, bounds;
    if (SDL_GetDisplayUsableBounds(0, &bounds) == 0) usable = bounds;
    const int h = std::max(360, std::min({810, int(usable.w * .92 * 9 / 16), int(usable.h * .9)}));
    win = SDL_CreateWindow("Gridlock '02", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, h * 16 / 9, h,
                           SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) return false;
    SDL_SetWindowMinimumSize(win, 640, 360);
    ctx = SDL_GL_CreateContext(win);
    if (!ctx) return false;
    SDL_GL_SetSwapInterval(1);
    labels();
    return true;
  }

  bool menus() const { return game.mode == Game::TITLE || game.mode == Game::PAUSE; }

  void grab(bool on) {
    if (on == grabbed) return;
    if (SDL_SetRelativeMouseMode(on ? SDL_TRUE : SDL_FALSE) == 0) grabbed = on;
  }

  void away() {
    held.none(game.in);
    game.in.any = false;
    front.press = front.click = false;
    grab(false);
    if (ready && game.mode == Game::PLAY) {
      game.mode = Game::PAUSE;
      front.openPause();
    }
  }

  void point(int x, int y) {
    int w, h;
    SDL_GetWindowSize(win, &w, &h);
    front.point(float(x) / std::max(1, w), float(y) / std::max(1, h));
  }

  void pump() {
    SDL_Event e;
    auto &in = game.in;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) {
        quit = true;
      } else if (e.type == SDL_WINDOWEVENT &&
                 (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST || e.window.event == SDL_WINDOWEVENT_MINIMIZED)) {
        away();
      } else if (e.type == SDL_KEYMAPCHANGED) {
        labels();
      } else if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_F11) {
        const bool full = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN;
        if (SDL_SetWindowFullscreen(win, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) < 0)
          fprintf(stderr, "Could not change fullscreen mode: %s\n", SDL_GetError());
      } else if (!ready) {
        continue;
      } else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
        if (e.key.repeat) continue;
        const auto k = e.key.keysym.scancode;
        const auto mods = e.key.keysym.mod;
        if (k == SDL_SCANCODE_LSHIFT || k == SDL_SCANCODE_RSHIFT)
          held.set(SRC_SHIFT, mods & KMOD_SHIFT, in);
        else if (k == SDL_SCANCODE_LCTRL || k == SDL_SCANCODE_RCTRL)
          held.set(SRC_CTRL, mods & KMOD_CTRL, in);
        else
          held.set(source(k), e.type == SDL_KEYDOWN, in);
      } else if (e.type == SDL_MOUSEMOTION) {
        if (menus()) {
          point(e.motion.x, e.motion.y);
        } else if (grabbed) {
          in.mx += e.motion.xrel;
          in.my += e.motion.yrel;
        }
      } else if (e.type == SDL_MOUSEWHEEL && menus()) {
        // SDL's positive wheel direction is up.
        front.wheel += e.wheel.preciseY * (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1);
      } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        const bool down = e.type == SDL_MOUSEBUTTONDOWN;
        const bool left = e.button.button == SDL_BUTTON_LEFT;
        const bool right = e.button.button == SDL_BUTTON_RIGHT;
        if (!down && left) held.set(SRC_LEFT, false, in);
        if (!down && right) held.set(SRC_RIGHT, false, in);
        if (menus() && left) {
          point(e.button.x, e.button.y);
          if (!down) front.click = front.press;
          front.press = down;
        } else if (down && grabbed && (left || right)) {
          held.set(left ? SRC_LEFT : SRC_RIGHT, true, in);
        } else if (down && left && game.mode == Game::PLAY) {
          grab(true);
        }
      }
    }
  }

  void place() {
    SDL_GL_GetDrawableSize(win, &pw, &ph);
    pw = std::max(pw, 1);
    ph = std::max(ph, 1);
    scale = std::min(1.f, 1700.f / pw);
    SDL_DisplayMode mode;
    const int display = SDL_GetWindowDisplayIndex(win);
    pace.screen(display >= 0 && SDL_GetCurrentDisplayMode(display, &mode) == 0 ? mode.refresh_rate : 0);
    R.budget = float(std::min(13.5, 1000 / pace.hz * (pace.hz > 90 ? 1.62 : .82)));
  }

  void loading(float progress) {
    pump();
    if (quit) return;
    place();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    front.loading(progress, 0, pw, ph);
    SDL_GL_SwapWindow(win);
  }

  int run() {
    if (!open()) {
      fprintf(stderr, "Could not open an SDL OpenGL 4.1 window: %s\n", SDL_GetError());
      return 1;
    }
    saves.open(Saves::folder());
    game.init([this](float k) { loading(k); });
    place();
    if (!quit) game.warm(0, pw, ph, scale, [this](float k) { loading(.95f + .05f * k); });
    game.in = Input();
    held.none(game.in);
    ready = true;
    if (!quit) snd.start();

    while (!quit && !front.quit) {
      pump();
      if (quit) break;
      const auto flags = SDL_GetWindowFlags(win);
      const bool active = flags & SDL_WINDOW_INPUT_FOCUS;
      ears.away = !active;
      R.dozing = !active || (flags & SDL_WINDOW_MINIMIZED);
      if (R.dozing) SDL_Delay(40);
      if (flags & SDL_WINDOW_MINIMIZED) continue;

      place();
      const bool wasMenu = menus();
      const double begin = now();
      game.frame(pace.step(begin), 0, pw, ph, scale * R.scale);
      if (menus()) {
        grab(false);
        if (!wasMenu) {
          held.set(SRC_LEFT, false, game.in);
          held.set(SRC_RIGHT, false, game.in);
        }
      } else if (wasMenu && active && (flags & SDL_WINDOW_MOUSE_FOCUS)) {
        front.press = false;
        grab(true);
      }
      pace.cost(std::max(float((now() - begin) * 1000), R.gpuMs));
      const double wait = pace.wait(now());
      if (wait > 0) {
        glFlush();
        std::this_thread::sleep_for(std::chrono::duration<double>(wait));
      }
      const double swap = now();
      SDL_GL_SwapWindow(win);
      pace.shown(swap, now());
    }
    saves.quit();
    grab(false);
    snd.stop();
    W.shut();
    return 0;
  }
};
}  // namespace

int main() {
  return LinuxWindow().run();
}
#endif
