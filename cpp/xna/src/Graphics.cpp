// Microsoft.Xna.Framework.Graphics on OpenGL 3.3 core.
//
// Conventions (as MonoGame 3.8 DesktopGL, without its optional half-pixel offset):
//  - XNA matrices are uploaded as they are: XNA's row-vector `v * M` equals GL's `M^T * v`, and uploading the
//    row-major floats without transposing hands GL exactly M^T.
//  - Clip-space z is remapped from D3D's [0, w] to GL's [-w, w].
//  - Render targets are drawn upside down (y flipped in the vertex shader), so their row 0 is the top of the image,
//    like every texture uploaded from XNB data; the cull winding flips with them.
#include "stubs/stubs.h"

#include "gl.h"

#include <SDL.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <vector>

using namespace bj::gl;
using ::cs::Ref;

namespace Microsoft::Xna::Framework::Graphics {

namespace {

GraphicsDevice* sCurrent = nullptr;

const char* kVertexShader = R"(#version 330 core
uniform mat4 uMatrix;
uniform float uFlipY;
uniform float uVertexColor;
in vec3 aPosition;
in vec4 aColor;
in vec2 aTexCoord;
out vec4 vColor;
out vec2 vTexCoord;
void main()
{
    vec4 p = uMatrix * vec4(aPosition, 1.0);
    p.y *= uFlipY;
    p.z = p.z * 2.0 - p.w;
    gl_Position = p;
    vColor = mix(vec4(1.0), aColor, uVertexColor);
    vTexCoord = aTexCoord;
}
)";

const char* kColorFragmentShader = R"(#version 330 core
in vec4 vColor;
in vec2 vTexCoord;
out vec4 fragColor;
void main() { fragColor = vColor; }
)";

const char* kTextureFragmentShader = R"(#version 330 core
uniform sampler2D uTexture;
in vec4 vColor;
in vec2 vTexCoord;
out vec4 fragColor;
void main() { fragColor = texture(uTexture, vTexCoord) * vColor; }
)";

const char* const kAttributes[] = {"aPosition", "aColor", "aTexCoord", nullptr};

GLenum GlBlend(Blend b)
{
    switch (b)
    {
    case Blend::One: return GL_ONE;
    case Blend::Zero: return GL_ZERO;
    case Blend::SourceColor: return GL_SRC_COLOR;
    case Blend::InverseSourceColor: return GL_ONE_MINUS_SRC_COLOR;
    case Blend::SourceAlpha: return GL_SRC_ALPHA;
    case Blend::InverseSourceAlpha: return GL_ONE_MINUS_SRC_ALPHA;
    case Blend::DestinationColor: return GL_DST_COLOR;
    case Blend::InverseDestinationColor: return GL_ONE_MINUS_DST_COLOR;
    case Blend::DestinationAlpha: return GL_DST_ALPHA;
    case Blend::InverseDestinationAlpha: return GL_ONE_MINUS_DST_ALPHA;
    case Blend::BlendFactor: return GL_CONSTANT_COLOR;
    case Blend::InverseBlendFactor: return GL_ONE_MINUS_CONSTANT_COLOR;
    case Blend::SourceAlphaSaturation: return GL_SRC_ALPHA_SATURATE;
    }
    return GL_ONE;
}

GLenum GlCompare(CompareFunction f)
{
    switch (f)
    {
    case CompareFunction::Always: return GL_ALWAYS;
    case CompareFunction::Never: return GL_NEVER;
    case CompareFunction::Less: return GL_LESS;
    case CompareFunction::LessEqual: return GL_LEQUAL;
    case CompareFunction::Equal: return GL_EQUAL;
    case CompareFunction::GreaterEqual: return GL_GEQUAL;
    case CompareFunction::Greater: return GL_GREATER;
    case CompareFunction::NotEqual: return GL_NOTEQUAL;
    }
    return GL_LEQUAL;
}

GLenum GlPrimitive(PrimitiveType type)
{
    switch (type)
    {
    case PrimitiveType::TriangleList: return GL_TRIANGLES;
    case PrimitiveType::TriangleStrip: return GL_TRIANGLE_STRIP;
    case PrimitiveType::LineList: return GL_LINES;
    case PrimitiveType::LineStrip: return GL_LINE_STRIP;
    case PrimitiveType::PointList: return GL_POINTS;
    }
    return GL_TRIANGLES;
}

struct GlFormat
{
    GLint internal;
    GLenum format, type;
    bool compressed;
    int blockBytes;  // compressed: bytes per 4x4 block; otherwise bytes per pixel
};

GlFormat FormatOf(SurfaceFormat f)
{
    switch (f)
    {
    case SurfaceFormat::Color: return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false, 4};
    case SurfaceFormat::Bgr565: return {GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, false, 2};
    case SurfaceFormat::Bgra5551: return {GL_RGB5_A1, GL_BGRA, GL_UNSIGNED_SHORT_1_5_5_5_REV, false, 2};
    case SurfaceFormat::Bgra4444: return {GL_RGBA4, GL_BGRA, GL_UNSIGNED_SHORT_4_4_4_4_REV, false, 2};
    case SurfaceFormat::Alpha8: return {GL_R8, GL_RED, GL_UNSIGNED_BYTE, false, 1};
    case SurfaceFormat::Dxt1: return {GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, 0, 0, true, 8};
    case SurfaceFormat::Dxt3: return {GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, 0, 0, true, 16};
    case SurfaceFormat::Dxt5: return {GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 0, 0, true, 16};
    default: break;
    }
    throw std::runtime_error("unsupported SurfaceFormat " + std::to_string(int(f)));
}

}  // namespace

// ---- resources and states ------------------------------------------------------------------------------------------

Ref<GraphicsDevice> GraphicsResource::GraphicsDevice() { return Ref<xg::GraphicsDevice>(GraphicsDevice::Current()); }

Ref<SamplerState> SamplerStateCollection::get_Item(int32_t index)
{
    if (uint32_t(index) >= 4) ::cs::ThrowArgumentOutOfRange("index");
    return slots_[index];
}

void SamplerStateCollection::set_Item(int32_t index, const Ref<SamplerState>& value)
{
    if (uint32_t(index) >= 4) ::cs::ThrowArgumentOutOfRange("index");
    slots_[index] = value;
}

Ref<GraphicsAdapter> GraphicsAdapter::DefaultAdapter()
{
    static Ref<GraphicsAdapter> adapter = ::cs::New<GraphicsAdapter>();
    return adapter;
}

Ref<DisplayMode> GraphicsAdapter::CurrentDisplayMode()
{
    SDL_DisplayMode mode{};
    if (SDL_GetDesktopDisplayMode(0, &mode) != 0) return ::cs::New<DisplayMode>(1280, 720);
    return ::cs::New<DisplayMode>(mode.w, mode.h);
}

// ---- textures ------------------------------------------------------------------------------------------------------

namespace {

// Textures released off the main thread; their GL names are deleted at the next draw (see DeleteReleasedTextures).
// Never destroyed: textures held by static fields are released while statics are torn down at exit.
struct Released
{
    std::mutex mutex;
    std::vector<GLuint> names;
};
Released& ReleasedTextures()
{
    static Released* released = new Released();
    return *released;
}

void ReleaseTexture(GLuint handle)
{
    if (handle == 0 || sCurrent == nullptr) return;
    if (IsMainThread())
    {
        glDeleteTextures(1, &handle);
        return;
    }
    Released& r = ReleasedTextures();
    std::lock_guard<std::mutex> lock(r.mutex);
    r.names.push_back(handle);
}

void DeleteReleasedTextures()
{
    std::vector<GLuint> names;
    {
        Released& r = ReleasedTextures();
        std::lock_guard<std::mutex> lock(r.mutex);
        names.swap(r.names);
    }
    if (!names.empty()) glDeleteTextures(GLsizei(names.size()), names.data());
}

}  // namespace

Texture2D::Texture2D(const Ref<xg::GraphicsDevice>&, int32_t width, int32_t height, bool, SurfaceFormat format)
{
    Create(width, height, format, 1);
}

Texture2D::~Texture2D()
{
    ReleaseTexture(handle_);
}

void Texture2D::Dispose()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ReleaseTexture(handle_);
        handle_ = 0;
        pending_.reset();
    }
    GraphicsResource::Dispose();
}

size_t Texture2D::DataSize() const
{
    GlFormat f = FormatOf(format_);
    if (f.compressed) return size_t((width_ + 3) / 4) * size_t((height_ + 3) / 4) * size_t(f.blockBytes);
    return size_t(width_) * size_t(height_) * size_t(f.blockBytes);
}

void Texture2D::Create(int32_t width, int32_t height, SurfaceFormat format, int levels)
{
    if (width <= 0 || height <= 0) ::cs::ThrowArgumentOutOfRange("width");
    width_ = width;
    height_ = height;
    format_ = format;
    levels_ = levels;
    std::lock_guard<std::mutex> lock(mutex_);
    if (IsMainThread()) CreateGl();
    else
    {
        pending_ = std::make_unique<Pending>();
        pending_->create = true;
    }
}

void Texture2D::CreateGl()
{
    GlFormat f = FormatOf(format_);
    glGenTextures(1, &handle_);
    glBindTexture(GL_TEXTURE_2D, handle_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (!f.compressed) glTexImage2D(GL_TEXTURE_2D, 0, f.internal, width_, height_, 0, f.format, f.type, nullptr);
}

void Texture2D::Upload(const void* bytes)
{
    GlFormat f = FormatOf(format_);
    glBindTexture(GL_TEXTURE_2D, handle_);
    if (f.compressed)
        glCompressedTexImage2D(GL_TEXTURE_2D, 0, GLenum(f.internal), width_, height_, 0, GLsizei(DataSize()), bytes);
    else
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width_, height_, f.format, f.type, bytes);
}

void Texture2D::RealizeLocked()
{
    if (!pending_) return;
    if (pending_->create || handle_ == 0) CreateGl();
    if (!pending_->data.empty()) Upload(pending_->data.data());
    pending_.reset();
}

unsigned Texture2D::GlHandle()
{
    std::lock_guard<std::mutex> lock(mutex_);
    RealizeLocked();
    return handle_;
}

void Texture2D::SetDataBytes(int level, const void* bytes, size_t size)
{
    if (level != 0) return;  // the game's textures have no mipmaps
    size_t need = DataSize();
    if (size < need) ::cs::ThrowArgument("data is too small");
    std::lock_guard<std::mutex> lock(mutex_);
    if (!IsMainThread())
    {
        if (!pending_) pending_ = std::make_unique<Pending>();
        auto* b = static_cast<const uint8_t*>(bytes);
        pending_->data.assign(b, b + need);
        return;
    }
    RealizeLocked();
    Upload(bytes);
}

void Texture2D::GetDataBytes(void* bytes, size_t size)
{
    GlFormat f = FormatOf(format_);
    if (f.compressed) ::cs::ThrowNotSupported("GetData on a compressed texture");
    size_t need = DataSize();
    if (size < need) ::cs::ThrowArgument("data is too small");
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_ && !pending_->data.empty())
    {
        std::memcpy(bytes, pending_->data.data(), need);
        return;
    }
    if (!IsMainThread()) ::cs::ThrowNotSupported("GetData on another thread after the texture was drawn");
    RealizeLocked();
    GLint previous = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
    GLuint fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, handle_, 0);
    glReadPixels(0, 0, width_, height_, f.format, f.type, bytes);
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(previous));
    glDeleteFramebuffers(1, &fbo);
}

Ref<Texture2D> Texture2D::FromStream(const Ref<xg::GraphicsDevice>&, const Ref<::cs::Stream>&)
{
    // Only used for Xbox LIVE gamer pictures, which this port never has.
    ::cs::ThrowNotSupported("Texture2D.FromStream");
}

RenderTarget2D::RenderTarget2D(const Ref<xg::GraphicsDevice>& device, int32_t width, int32_t height)
    : RenderTarget2D(device, width, height, false, SurfaceFormat::Color, DepthFormat::None)
{
}

RenderTarget2D::RenderTarget2D(const Ref<xg::GraphicsDevice>&, int32_t width, int32_t height, bool, SurfaceFormat format,
                               DepthFormat depth)
{
    Create(width, height, format, 1);
    CreateTarget(depth);
}

void RenderTarget2D::CreateTarget(DepthFormat depth)
{
    // A framebuffer belongs to the context that made it, so render targets are main-thread only.
    if (!IsMainThread()) throw std::runtime_error("render targets must be created on the main thread");
    GLint previous = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, handle_, 0);
    if (depth != DepthFormat::None)
    {
        glGenRenderbuffers(1, &depthRb_);
        glBindRenderbuffer(GL_RENDERBUFFER, depthRb_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width_, height_);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRb_);
    }
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    // A new render target starts transparent black, as on XNA.
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(0, 0, 0, 0);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | (depthRb_ ? GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT : 0));
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(previous));
    if (status != GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error("render target framebuffer incomplete");
}

RenderTarget2D::~RenderTarget2D()
{
    if (sCurrent == nullptr || !IsMainThread()) return;  // a framebuffer name means nothing in another context
    if (fbo_ != 0) glDeleteFramebuffers(1, &fbo_);
    if (depthRb_ != 0) glDeleteRenderbuffers(1, &depthRb_);
}

void RenderTarget2D::Dispose()
{
    if (sCurrent != nullptr && IsMainThread())
    {
        if (fbo_ != 0) glDeleteFramebuffers(1, &fbo_);
        if (depthRb_ != 0) glDeleteRenderbuffers(1, &depthRb_);
    }
    fbo_ = depthRb_ = 0;
    Texture2D::Dispose();
}

// ---- effects -------------------------------------------------------------------------------------------------------

void EffectPass::Apply()
{
    if (effect_ != nullptr) effect_->ApplyPass();
}

BasicEffect::BasicEffect(const Ref<xg::GraphicsDevice>&)
{
    auto pass = ::cs::New<EffectPass>(static_cast<Effect*>(this));
    technique_ = ::cs::New<EffectTechnique>(::cs::New<EffectPassCollection>(pass));
}

void BasicEffect::ApplyPass()
{
    xg::GraphicsDevice* device = xg::GraphicsDevice::Current();
    if (device == nullptr) return;
    xf::Matrix wvp = xf::Matrix::Multiply(xf::Matrix::Multiply(world_, view_), projection_);
    device->SetEffectState(wvp, textureEnabled_ ? texture_.get() : nullptr, vertexColorEnabled_);
}

// ---- device --------------------------------------------------------------------------------------------------------

GraphicsDevice::GraphicsDevice()
{
    presentation_ = ::cs::New<xg::PresentationParameters>();
    blend_ = xg::BlendState::Opaque;
    depth_ = xg::DepthStencilState::Default;
    rasterizer_ = xg::RasterizerState::CullCounterClockwise;
    samplers_ = ::cs::New<xg::SamplerStateCollection>();
    for (int i = 0; i < 4; ++i) samplers_->set_Item(i, xg::SamplerState::LinearWrap);

    const char* fragments[2] = {kColorFragmentShader, kTextureFragmentShader};
    for (int i = 0; i < 2; ++i)
    {
        Program& p = programs_[i];
        p.id = BuildProgram(kVertexShader, fragments[i], kAttributes);
        p.matrix = glGetUniformLocation(p.id, "uMatrix");
        p.fixup = glGetUniformLocation(p.id, "uFlipY");
        p.texture = glGetUniformLocation(p.id, "uVertexColor");  // reused slot: vertex colour switch
        glUseProgram(p.id);
        GLint sampler = glGetUniformLocation(p.id, "uTexture");
        if (sampler >= 0) glUniform1i(sampler, 0);
    }
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ibo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);

    glGenSamplers(4, samplerObjects_);
    for (int i = 0; i < 4; ++i)
    {
        bool linear = (i & 2) != 0, wrap = (i & 1) != 0;
        glSamplerParameteri(samplerObjects_[i], GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
        glSamplerParameteri(samplerObjects_[i], GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
        glSamplerParameteri(samplerObjects_[i], GL_TEXTURE_WRAP_S, wrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glSamplerParameteri(samplerObjects_[i], GL_TEXTURE_WRAP_T, wrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    sCurrent = this;
}

GraphicsDevice::~GraphicsDevice()
{
    if (sCurrent == this) sCurrent = nullptr;
}

GraphicsDevice* GraphicsDevice::Current() { return sCurrent; }

void GraphicsDevice::ResizeBackBuffer(int32_t width, int32_t height)
{
    presentation_->SetBackBufferWidth(width);
    presentation_->SetBackBufferHeight(height);
    if (!target_) viewport_ = xg::Viewport(0, 0, width, height);
}

int32_t GraphicsDevice::TargetWidth() const { return target_ ? target_->Width() : presentation_->BackBufferWidth(); }
int32_t GraphicsDevice::TargetHeight() const { return target_ ? target_->Height() : presentation_->BackBufferHeight(); }

void GraphicsDevice::SetViewport(const xg::Viewport& v) { viewport_ = v; }

void GraphicsDevice::ApplyViewport()
{
    if (target_) glViewport(viewport_.X, viewport_.Y, viewport_.Width, viewport_.Height);
    else glViewport(viewport_.X, TargetHeight() - viewport_.Y - viewport_.Height, viewport_.Width, viewport_.Height);
}

void GraphicsDevice::SetRenderTarget(const Ref<RenderTarget2D>& target)
{
    target_ = target;
    glBindFramebuffer(GL_FRAMEBUFFER, target ? target->Framebuffer() : 0);
    viewport_ = xg::Viewport(0, 0, TargetWidth(), TargetHeight());
}

Ref<::cs::Array<RenderTargetBinding>> GraphicsDevice::GetRenderTargets()
{
    if (!target_) return ::cs::New<::cs::Array<RenderTargetBinding>>(0);
    auto result = ::cs::New<::cs::Array<RenderTargetBinding>>(1);
    (*result)[0] = RenderTargetBinding(target_);
    return result;
}

void GraphicsDevice::Clear(const xf::Color& color)
{
    xf::Vector4 c = color.ToVector4();
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(c.X, c.Y, c.Z, c.W);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void GraphicsDevice::SetEffectState(const xf::Matrix& worldViewProjection, Texture2D* texture, bool vertexColor)
{
    effectMatrix_ = worldViewProjection;
    effectTexture_ = texture;
    effectVertexColor_ = vertexColor;
}

void GraphicsDevice::ApplyState()
{
    DeleteReleasedTextures();
    xg::BlendState* b = blend_.get();
    if (b == nullptr || (b->colorSrc_ == Blend::One && b->colorDst_ == Blend::Zero && b->alphaSrc_ == Blend::One &&
                         b->alphaDst_ == Blend::Zero))
        glDisable(GL_BLEND);
    else
    {
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFuncSeparate(GlBlend(b->colorSrc_), GlBlend(b->colorDst_), GlBlend(b->alphaSrc_), GlBlend(b->alphaDst_));
    }

    xg::DepthStencilState* d = depth_.get();
    if (d != nullptr && d->enable_)
    {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GlCompare(d->func_));
    }
    else glDisable(GL_DEPTH_TEST);
    glDepthMask(d != nullptr && d->write_ ? GL_TRUE : GL_FALSE);

    xg::RasterizerState* r = rasterizer_.get();
    xg::CullMode cull = r != nullptr ? r->cull_ : xg::CullMode::None;
    if (cull == xg::CullMode::None) glDisable(GL_CULL_FACE);
    else
    {
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        // On the back buffer a triangle winds the same way on screen in D3D and GL (both put NDC +y at the top);
        // render targets are drawn upside down, which reverses it.
        bool ccwFront = cull == xg::CullMode::CullClockwiseFace;
        if (target_) ccwFront = !ccwFront;
        glFrontFace(ccwFront ? GL_CCW : GL_CW);
    }
    glPolygonMode(GL_FRONT_AND_BACK, r != nullptr && r->fill_ == xg::FillMode::WireFrame ? GL_LINE : GL_FILL);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    ApplyViewport();
}

int32_t GraphicsDevice::VertexCount(PrimitiveType type, int32_t primitives)
{
    switch (type)
    {
    case PrimitiveType::TriangleList: return primitives * 3;
    case PrimitiveType::TriangleStrip: return primitives + 2;
    case PrimitiveType::LineList: return primitives * 2;
    case PrimitiveType::LineStrip: return primitives + 1;
    case PrimitiveType::PointList: return primitives;
    }
    return 0;
}

void GraphicsDevice::DrawUser(PrimitiveType type, const VertexLayout& layout, const void* vertices, int32_t vertexCount,
                              const int16_t* indices, int32_t indexCount)
{
    if (vertexCount <= 0) return;
    ApplyState();

    bool textured = effectTexture_ != nullptr && layout.texCoord >= 0 && effectTexture_->GlHandle() != 0;
    Program& p = programs_[textured ? 1 : 0];
    glUseProgram(p.id);
    // Row-major XNA floats as GL's column-major: see the comment at the top.
    glUniformMatrix4fv(p.matrix, 1, GL_FALSE, &effectMatrix_.M11);
    glUniform1f(p.fixup, target_ ? -1.0f : 1.0f);
    glUniform1f(p.texture, effectVertexColor_ && layout.color >= 0 ? 1.0f : 0.0f);
    if (textured)
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, effectTexture_->GlHandle());
        Ref<SamplerState> s = samplers_->get_Item(0);
        int index = s ? (s->IsLinear() ? 2 : 0) + (s->IsWrap() ? 1 : 0) : 2;
        glBindSampler(0, samplerObjects_[index]);
    }

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(vertexCount) * layout.stride, vertices, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, layout.stride, reinterpret_cast<const void*>(intptr_t(layout.position)));
    if (layout.color >= 0)
    {
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, layout.stride, reinterpret_cast<const void*>(intptr_t(layout.color)));
    }
    else glDisableVertexAttribArray(1);
    if (layout.texCoord >= 0)
    {
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, layout.stride, reinterpret_cast<const void*>(intptr_t(layout.texCoord)));
    }
    else glDisableVertexAttribArray(2);

    if (indices != nullptr)
    {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indexCount) * 2, indices, GL_STREAM_DRAW);
        glDrawElements(GlPrimitive(type), indexCount, GL_UNSIGNED_SHORT, nullptr);
    }
    else glDrawArrays(GlPrimitive(type), 0, vertexCount);
}

// ---- sprite batch --------------------------------------------------------------------------------------------------

SpriteBatch::SpriteBatch(const Ref<xg::GraphicsDevice>& device) : device_(device) {}

void SpriteBatch::Begin(SpriteSortMode, const Ref<xg::BlendState>& blend, const Ref<xg::SamplerState>& sampler,
                        const Ref<xg::DepthStencilState>& depth, const Ref<xg::RasterizerState>& rasterizer,
                        const Ref<xg::Effect>&, const ::cs::Nullable<xf::Matrix>& transform)
{
    if (begun_) ::cs::ThrowInvalidOperation("Begin cannot be called again until End has been called");
    begun_ = true;
    blend_ = blend ? blend : xg::BlendState::AlphaBlend;
    sampler_ = sampler ? sampler : xg::SamplerState::LinearClamp;
    depth_ = depth ? depth : xg::DepthStencilState::None;
    rasterizer_ = rasterizer ? rasterizer : xg::RasterizerState::CullCounterClockwise;
    transform_ = transform.HasValue() ? transform.Value() : xf::Matrix::Identity();
    items_.clear();
}

void SpriteBatch::Draw(const Ref<xg::Texture2D>& texture, const xf::Rectangle& destination, const xf::Color& color)
{
    if (!begun_) ::cs::ThrowInvalidOperation("Begin must be called before Draw");
    if (!texture) ::cs::ThrowArgumentNull("texture");
    items_.push_back({texture, destination, color});
}

void SpriteBatch::Draw(const Ref<xg::Texture2D>& texture, const xf::Rectangle& destination, const ::cs::Nullable<xf::Rectangle>& source,
                       const xf::Color& color)
{
    Draw(texture, destination, color);
    if (!source.HasValue()) return;
    xf::Rectangle s = source.Value();
    float w = float(std::max(texture->Width(), 1)), h = float(std::max(texture->Height(), 1));
    Item& item = items_.back();
    item.u0 = float(s.X) / w;
    item.v0 = float(s.Y) / h;
    item.u1 = float(s.X + s.Width) / w;
    item.v1 = float(s.Y + s.Height) / h;
}

void SpriteBatch::End()
{
    if (!begun_) ::cs::ThrowInvalidOperation("Begin must be called before End");
    begun_ = false;
    xg::GraphicsDevice* device = device_ ? device_.get() : xg::GraphicsDevice::Current();
    if (device == nullptr || items_.empty()) return;

    device->SetBlendState(blend_);
    device->SetDepthStencilState(depth_);
    device->SetRasterizerState(rasterizer_);
    device->SamplerStates()->set_Item(0, sampler_);
    xg::Viewport vp = device->Viewport();
    xf::Matrix projection = xf::Matrix::CreateOrthographicOffCenter(0, float(vp.Width), float(vp.Height), 0, 0, -1);
    xf::Matrix matrix = xf::Matrix::Multiply(transform_, projection);

    auto vertices = ::cs::New<::cs::Array<VertexPositionColorTexture>>(4);
    auto indices = ::cs::New<::cs::Array<int16_t>>(6);
    const int16_t quad[6] = {0, 1, 2, 1, 3, 2};
    for (int i = 0; i < 6; ++i) (*indices)[i] = quad[i];
    for (const Item& item : items_)
    {
        float x0 = float(item.dest.X), y0 = float(item.dest.Y);
        float x1 = x0 + float(item.dest.Width), y1 = y0 + float(item.dest.Height);
        (*vertices)[0] = VertexPositionColorTexture(xf::Vector3(x0, y0, 0), item.color, xf::Vector2(item.u0, item.v0));
        (*vertices)[1] = VertexPositionColorTexture(xf::Vector3(x1, y0, 0), item.color, xf::Vector2(item.u1, item.v0));
        (*vertices)[2] = VertexPositionColorTexture(xf::Vector3(x0, y1, 0), item.color, xf::Vector2(item.u0, item.v1));
        (*vertices)[3] = VertexPositionColorTexture(xf::Vector3(x1, y1, 0), item.color, xf::Vector2(item.u1, item.v1));
        device->SetEffectState(matrix, item.texture.get(), true);
        device->DrawUserIndexedPrimitives(PrimitiveType::TriangleList, vertices, 0, 4, indices, 0, 2);
    }
    items_.clear();
}

}  // namespace Microsoft::Xna::Framework::Graphics
