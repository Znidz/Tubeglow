// Tubeglow in a browser: the same engine and screen effects as the TV app. The page calls these.
#include <GLES3/gl3.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#include <projectM-4/projectM.h>
#include "screen_effects.h"
#include <cstdio>

static projectm_handle pm;
static projectmtv::ScreenEffects effects;
static int pictureW = 640, pictureH = 360, surfaceW = 1280, surfaceH = 720;
static int failures;
static void Failed(const char*, const char* message, void*) { ++failures; std::printf("preset: %s\n", message ? message : ""); }

extern "C" {
EMSCRIPTEN_KEEPALIVE int tg_start() {
    EmscriptenWebGLContextAttributes a;
    emscripten_webgl_init_context_attributes(&a);
    a.majorVersion = 2; a.alpha = 0; a.depth = 0; a.stencil = 0; a.antialias = 0;
    a.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
    auto gl = emscripten_webgl_create_context("#screen", &a);
    if (gl <= 0) return 1;
    emscripten_webgl_make_context_current(gl);
    pm = projectm_create();
    if (!pm) return 2;
    projectm_set_preset_locked(pm, true);  // the page changes the visuals
    projectm_set_mesh_size(pm, 48, 32);
    projectm_set_fps(pm, 60);
    projectm_opengl_set_line_reference_size(pm, 1024, 768);
    projectm_set_preset_switch_failed_event_callback(pm, Failed, nullptr);
    projectm_set_window_size(pm, pictureW, pictureH);
    return 0;
}
EMSCRIPTEN_KEEPALIVE void tg_size(int pw, int ph, int sw, int sh) {
    pictureW = pw; pictureH = ph; surfaceW = sw; surfaceH = sh;
    projectm_set_window_size(pm, pw, ph);
}
EMSCRIPTEN_KEEPALIVE void tg_effects(int glow, int scanlines, int tube, int noise) { effects.Set(glow, scanlines, tube, noise); }
EMSCRIPTEN_KEEPALIVE int tg_load(const char* preset, double blendSeconds) {
    const int before = failures;
    projectm_set_soft_cut_duration(pm, blendSeconds);
    projectm_load_preset_data(pm, preset, blendSeconds > 0);
    return failures == before;
}
EMSCRIPTEN_KEEPALIVE void tg_audio(const float* stereo, int frames) { projectm_pcm_add_float(pm, stereo, frames, PROJECTM_STEREO); }
EMSCRIPTEN_KEEPALIVE void tg_draw(double seconds) {
    // Without effects the picture has the canvas's size, and is drawn straight to it.
    const GLuint target = effects.Begin(pictureW, pictureH);
    projectm_opengl_render_frame_fbo(pm, target);
    effects.Present(surfaceW, surfaceH, seconds);
}
EMSCRIPTEN_KEEPALIVE int tg_error() { return glGetError(); }
}
