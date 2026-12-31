// Tubeglow: the old-TV picture. The visuals are drawn small into a texture; this stretches them over
// the whole surface with glow, scanlines, a curved tube and noise, in one full-size pass.
//
// Cost: three passes at about 240x135 for the glow, and one simple pass at the surface size. It does
// not depend on the preset, unlike everything before it.
//
// GL thread only, except Set().
#pragma once

#include <GLES3/gl3.h>

#include <atomic>

namespace projectmtv {

class ScreenEffects {
public:
    static constexpr int kMaxLevel = 3;

    // Strengths 0 (off) to 3. Any thread.
    void Set(int glow, int scanlines, int tube, int noise);
    bool Enabled() const { return settings_.load() != 0; }

    // Framebuffer the picture has to be drawn to for a picture of this size. 0 (the surface) when
    // the effects are off or not available.
    GLuint Begin(int width, int height);
    GLuint Target() const { return target_; }

    // Draws the picture of the last Begin() to the surface. Does nothing if that returned 0.
    void Present(int surfaceWidth, int surfaceHeight, double seconds);

    void Release();  // the context must be current
    void Forget();   // the context is gone

private:
    struct Buffer { GLuint texture = 0, framebuffer = 0; int width = 0, height = 0; };
    struct Mix { GLuint program = 0; bool failed = false; GLint levels = -1, size = -1, seed = -1; };

    static bool Resize(Buffer& buffer, int width, int height);
    static void Delete(Buffer& buffer);
    bool EnsureGlowPrograms();
    Mix& MixFor(int variant);

    std::atomic<unsigned> settings_{0};
    GLuint target_ = 0;
    bool failed_ = false;
    Buffer picture_, glow_, blurred_;
    GLuint bright_ = 0, blur_ = 0, vao_ = 0;
    GLint brightStep_ = -1, blurStep_ = -1;
    Mix mix_[8];
};

}  // namespace projectmtv
