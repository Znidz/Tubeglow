#include "screen_effects.h"

#include <android/log.h>
#include "projectM-4/projectM.h"

#include <algorithm>
#include <cmath>
#include <string>

#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "ProjectMTV", __VA_ARGS__)

namespace projectmtv {
namespace {

enum Variant { kGlow = 1, kTube = 2, kNoise = 4 };

constexpr int kGlowHeight = 135;
constexpr int kScanlines = 270;  // per picture height: four screen pixels each at 1080p

const char* const kVertex = R"(#version 300 es
out highp vec2 uv;
void main() {
    uv = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);
    gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
}
)";

// The average brightness of the glow is read once per frame, here, so that a bright picture is not
// washed out by its own glow.
const char* const kMixVertex = R"(#version 300 es
uniform highp vec4 levels;
#ifdef GLOW
uniform mediump sampler2D glow;
#endif
out highp vec2 uv;
flat out mediump float glowAmount;
void main() {
    uv = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);
    gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
    glowAmount = 0.0;
#ifdef GLOW
    mediump vec3 average = vec3(0.0);
    for (int i = 0; i < 16; ++i)
        average += textureLod(glow, (vec2(float(i % 4), float(i / 4)) + 0.5) * 0.25, 0.0).rgb * 0.0625;
    glowAmount = levels.x * clamp(1.1 - 2.6 * max(average.r, max(average.g, average.b)), 0.12, 1.0);
#endif
}
)";

const char* const kBright = R"(#version 300 es
precision mediump float;
uniform sampler2D source;
uniform highp vec2 stride;
in highp vec2 uv;
out vec4 color;
void main() {
    vec3 c = 0.25 * (texture(source, uv + stride * vec2(-1.0, -1.0)).rgb + texture(source, uv + stride * vec2(1.0, -1.0)).rgb
                   + texture(source, uv + stride * vec2(-1.0, 1.0)).rgb + texture(source, uv + stride).rgb);
    color = vec4(max(c - 0.3, 0.0) * 1.4, 1.0);
}
)";

const char* const kBlur = R"(#version 300 es
precision mediump float;
uniform sampler2D source;
uniform highp vec2 stride;
in highp vec2 uv;
out vec4 color;
void main() {
    vec3 c = texture(source, uv).rgb * 0.18;
    c += (texture(source, uv + stride * 1.45).rgb + texture(source, uv - stride * 1.45).rgb) * 0.24;
    c += (texture(source, uv + stride * 3.4).rgb + texture(source, uv - stride * 3.4).rgb) * 0.12;
    c += (texture(source, uv + stride * 5.4).rgb + texture(source, uv - stride * 5.4).rgb) * 0.05;
    color = vec4(c, 1.0);
}
)";

// levels: glow, scanlines, tube, noise (0..1). size: surface size, scanline height in pixels.
const char* const kMix = R"(#version 300 es
precision mediump float;
uniform sampler2D source;
#ifdef GLOW
uniform mediump sampler2D glow;  // same precision as in the vertex shader, or the program does not link
#endif
uniform highp vec4 levels;
uniform highp vec3 size;
uniform highp vec2 seed;
in highp vec2 uv;
flat in mediump float glowAmount;
out vec4 color;
#ifdef NOISE
highp float hash(highp vec2 p) {
    highp vec3 q = fract(p.xyx * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
#endif
void main() {
    highp vec2 p = uv;
#ifdef TUBE
    highp vec2 d = uv * 2.0 - 1.0;
    d *= 1.0 + levels.z * vec2(0.05, 0.08) * d.yx * d.yx;
    p = d * 0.5 + 0.5;
#endif
#ifdef NOISE
    p.x += (hash(vec2(floor(gl_FragCoord.y / size.z), seed.x)) - 0.5) * 0.003 * levels.w;
#endif
    vec3 c = texture(source, p).rgb;
    float peak = max(c.r, max(c.g, c.b));
    // A bright line spreads into the gap next to it, as on a tube.
    highp float row = fract(gl_FragCoord.y / size.z);
    float gap = 0.5 + 0.5 * cos(6.2832 * float(row));
    c *= (1.0 - levels.y * (0.85 - 0.35 * peak) * gap) * (1.0 + 0.32 * levels.y);
#ifdef TUBE
    // Red, green and blue stripes, one screen pixel each.
    float stripe = float(mod(floor(gl_FragCoord.x), 3.0));
    c *= mix(vec3(1.0), vec3(stripe < 0.5 ? 1.24 : 0.88, abs(stripe - 1.0) < 0.5 ? 1.24 : 0.88, stripe > 1.5 ? 1.24 : 0.88), 0.7 * levels.z);
#endif
#ifdef GLOW
    c += texture(glow, p).rgb * glowAmount * (1.0 - 0.6 * levels.y * gap);
#endif
#ifdef NOISE
    float grain = float(hash(floor(gl_FragCoord.xy * 0.5) + seed)) - 0.5;
    c += grain * levels.w * (0.10 + 0.16 * peak);
#endif
#ifdef TUBE
    highp vec2 e = 1.0 - abs(d);
    c *= clamp(float(e.x) * 90.0, 0.0, 1.0) * clamp(float(e.y) * 60.0, 0.0, 1.0);
    c *= 1.0 - 0.17 * levels.z * float(dot(d, d));
#endif
    color = vec4(c, 1.0);
}
)";

GLuint Compile(GLenum type, const std::string& source) {
    GLuint shader = glCreateShader(type);
    const char* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok) return shader;
    char log[512] = {0};
    glGetShaderInfoLog(shader, sizeof log, nullptr, log);
    LOGW("Screen effects shader: %s", log);
    glDeleteShader(shader);
    return 0;
}

GLuint Link(const std::string& vertex, const std::string& fragment) {
    GLuint vs = Compile(GL_VERTEX_SHADER, vertex);
    GLuint fs = vs ? Compile(GL_FRAGMENT_SHADER, fragment) : 0;
    GLuint program = 0;
    if (fs) {
        program = glCreateProgram();
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
        GLint ok = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[512] = {0};
            glGetProgramInfoLog(program, sizeof log, nullptr, log);
            LOGW("Screen effects program: %s", log);
            glDeleteProgram(program);
            program = 0;
        }
    }
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return program;
}

std::string WithDefines(const char* source, int variant) {
    std::string text = source;
    std::string defines;
    if (variant & kGlow) defines += "#define GLOW\n";
    if (variant & kTube) defines += "#define TUBE\n";
    if (variant & kNoise) defines += "#define NOISE\n";
    return text.insert(text.find('\n') + 1, defines);
}

// Saves the state the passes change and puts it back, so projectM's next frame is unaffected.
class SavedState {
public:
    SavedState() {
        glGetIntegerv(GL_CURRENT_PROGRAM, &program_);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao_);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active_);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_);
        glGetIntegerv(GL_VIEWPORT, viewport_);
        glGetBooleanv(GL_COLOR_WRITEMASK, mask_);
        for (int i = 0; i < 2; ++i) {
            glActiveTexture(GL_TEXTURE0 + i);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture_[i]);
            glGetIntegerv(GL_SAMPLER_BINDING, &sampler_[i]);
            glBindSampler(i, 0);  // projectM's sampler objects would override the textures' filtering
        }
        for (int i = 0; i < kCaps; ++i) {
            enabled_[i] = glIsEnabled(kCap[i]);
            glDisable(kCap[i]);
        }
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
    ~SavedState() {
        for (int i = 0; i < 2; ++i) {
            glActiveTexture(GL_TEXTURE0 + i);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture_[i]));
            glBindSampler(i, static_cast<GLuint>(sampler_[i]));
        }
        glActiveTexture(static_cast<GLenum>(active_));
        for (int i = 0; i < kCaps; ++i) if (enabled_[i]) glEnable(kCap[i]);
        glColorMask(mask_[0], mask_[1], mask_[2], mask_[3]);
        glBindVertexArray(static_cast<GLuint>(vao_));
        glUseProgram(static_cast<GLuint>(program_));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(draw_));
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read_));
        glViewport(viewport_[0], viewport_[1], viewport_[2], viewport_[3]);
    }
    SavedState(const SavedState&) = delete;
    SavedState& operator=(const SavedState&) = delete;

private:
    static constexpr int kCaps = 5;
    static constexpr GLenum kCap[kCaps] = {GL_BLEND, GL_DEPTH_TEST, GL_SCISSOR_TEST, GL_CULL_FACE, GL_STENCIL_TEST};
    GLint program_ = 0, vao_ = 0, active_ = 0, draw_ = 0, read_ = 0, viewport_[4] = {}, texture_[2] = {}, sampler_[2] = {};
    GLboolean mask_[4] = {}, enabled_[kCaps] = {};
};
constexpr GLenum SavedState::kCap[];

}  // namespace

void ScreenEffects::Set(int glow, int scanlines, int tube, int noise) {
    auto level = [](int value) { return static_cast<unsigned>(std::max(0, std::min(kMaxLevel, value))); };
    settings_ = level(glow) | level(scanlines) << 2 | level(tube) << 4 | level(noise) << 6;
}

bool ScreenEffects::Resize(Buffer& b, int width, int height) {
    if (b.framebuffer && b.width == width && b.height == height) return true;
    Delete(b);
    GLint draw = 0, read = 0, texture = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    glGenTextures(1, &b.texture);
    glBindTexture(GL_TEXTURE_2D, b.texture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width, height);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &b.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, b.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, b.texture, 0);
    const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(draw));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read));
    if (!ok) {
        Delete(b);
        return false;
    }
    b.width = width;
    b.height = height;
    return true;
}

void ScreenEffects::Delete(Buffer& b) {
    if (b.framebuffer) projectm_opengl_delete_framebuffers(1, &b.framebuffer);
    if (b.texture) glDeleteTextures(1, &b.texture);
    b = Buffer{};
}

bool ScreenEffects::EnsureGlowPrograms() {
    if (bright_ && blur_) return true;
    if (!bright_) bright_ = Link(kVertex, kBright);
    if (!blur_) blur_ = Link(kVertex, kBlur);
    if (!bright_ || !blur_) return false;
    brightStep_ = glGetUniformLocation(bright_, "stride");
    blurStep_ = glGetUniformLocation(blur_, "stride");
    return true;
}

ScreenEffects::Mix& ScreenEffects::MixFor(int variant) {
    Mix& mix = mix_[variant];
    if (mix.program || mix.failed) return mix;
    mix.program = Link(WithDefines(kMixVertex, variant), WithDefines(kMix, variant));
    mix.failed = !mix.program;
    if (mix.failed) return mix;
    mix.levels = glGetUniformLocation(mix.program, "levels");
    mix.size = glGetUniformLocation(mix.program, "size");
    mix.seed = glGetUniformLocation(mix.program, "seed");
    glUseProgram(mix.program);
    glUniform1i(glGetUniformLocation(mix.program, "source"), 0);
    glUniform1i(glGetUniformLocation(mix.program, "glow"), 1);
    return mix;
}

GLuint ScreenEffects::Begin(int width, int height) {
    target_ = 0;
    if (!Enabled()) {
        if (picture_.framebuffer) {
            Delete(picture_);
            Delete(glow_);
            Delete(blurred_);
        }
        return 0;
    }
    if (width <= 0 || height <= 0) return 0;
    if (!Resize(picture_, width, height)) {
        if (!failed_) LOGW("No %dx%d buffer for the screen effects", width, height);
        failed_ = true;
        return 0;
    }
    return target_ = picture_.framebuffer;
}

void ScreenEffects::Present(int surfaceWidth, int surfaceHeight, double seconds) {
    if (!target_ || surfaceWidth <= 0 || surfaceHeight <= 0) return;
    const unsigned settings = settings_.load();
    auto level = [settings](int shift) { return static_cast<float>(settings >> shift & 3) / kMaxLevel; };
    const float glow = level(0), scanlines = level(2), tube = level(4), noise = level(6);

    SavedState saved;
    if (!vao_) glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    int variant = (tube > 0 ? kTube : 0) | (noise > 0 ? kNoise : 0);

    const int glowHeight = std::min(kGlowHeight, picture_.height);
    const int glowWidth = std::max(1, picture_.width * glowHeight / picture_.height);
    if (glow > 0 && EnsureGlowPrograms() && Resize(glow_, glowWidth, glowHeight)
            && Resize(blurred_, glowWidth, glowHeight)) {
        variant |= kGlow;
        const float stepX = 1.f / glowWidth, stepY = 1.f / glowHeight;
        glActiveTexture(GL_TEXTURE0);
        glViewport(0, 0, glowWidth, glowHeight);
        auto pass = [&](const Buffer& from, const Buffer& to, GLint stride, float x, float y) {
            glBindFramebuffer(GL_FRAMEBUFFER, to.framebuffer);
            const GLenum attachment = GL_COLOR_ATTACHMENT0;
            glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &attachment);  // no need to load the old image
            glBindTexture(GL_TEXTURE_2D, from.texture);
            glUniform2f(stride, x, y);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        };
        glUseProgram(bright_);
        pass(picture_, glow_, brightStep_, stepX * 0.25f, stepY * 0.25f);
        glUseProgram(blur_);
        pass(glow_, blurred_, blurStep_, stepX, 0);
        pass(blurred_, glow_, blurStep_, 0, stepY);
    }

    Mix* mix = &MixFor(variant);
    if (!mix->program && variant) mix = &MixFor(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!mix->program) {
        // No shader works on this GPU: still show the picture.
        glBindFramebuffer(GL_READ_FRAMEBUFFER, picture_.framebuffer);
        glBlitFramebuffer(0, 0, picture_.width, picture_.height, 0, 0, surfaceWidth, surfaceHeight,
                          GL_COLOR_BUFFER_BIT, GL_LINEAR);
        return;
    }
    const GLenum surface = GL_COLOR;
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &surface);
    glViewport(0, 0, surfaceWidth, surfaceHeight);
    glUseProgram(mix->program);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, glow_.texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, picture_.texture);
    glUniform4f(mix->levels, glow * 1.1f, scanlines, tube, noise);
    glUniform3f(mix->size, static_cast<float>(surfaceWidth), static_cast<float>(surfaceHeight),
                static_cast<float>(std::max(2, static_cast<int>(std::lround(surfaceHeight / static_cast<double>(kScanlines))))));
    const double tick = std::floor(std::fmod(seconds, 60.0) * 24.0);  // the noise moves at film speed
    glUniform2f(mix->seed, static_cast<float>(std::fmod(tick * 17.0, 251.0)), static_cast<float>(std::fmod(tick * 31.0, 241.0)));
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void ScreenEffects::Release() {
    Delete(picture_);
    Delete(glow_);
    Delete(blurred_);
    if (bright_) glDeleteProgram(bright_);
    if (blur_) glDeleteProgram(blur_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    for (Mix& mix : mix_) if (mix.program) glDeleteProgram(mix.program);
    Forget();
}

void ScreenEffects::Forget() {
    picture_ = glow_ = blurred_ = Buffer{};
    target_ = bright_ = blur_ = vao_ = 0;
    failed_ = false;
    for (Mix& mix : mix_) mix = Mix{};
}

}  // namespace projectmtv
