// Microsoft.Xna.Framework.Graphics on OpenGL 3.3 core: the device, textures and render targets, the fixed set of
// states, BasicEffect (vertex colour, optional texture) and a minimal SpriteBatch.
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
//
// Member functions named like a type (GraphicsDevice(), Texture(), BlendState(), ...) hide that type inside the
// class, so the type is always spelled through the `xg` alias here.
#pragma once
#include "cs/Lang.h"
#include "bcl/Collections.h"
#include "xna/Math.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <type_traits>
#include <vector>

namespace Microsoft::Xna::Framework::Graphics {

namespace xg = ::Microsoft::Xna::Framework::Graphics;
namespace xf = ::Microsoft::Xna::Framework;

class GraphicsDevice;
class Texture2D;
class RenderTarget2D;

class GraphicsResource : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    GraphicsResource() {}
    void Dispose() override { disposed_ = true; }
    ::cs::Ref<xg::GraphicsDevice> GraphicsDevice();
    ::cs::String Name() { return name_; }
    void SetName(const ::cs::String& v) { name_ = v; }
    bool IsDisposed() const { return disposed_; }

protected:
    bool disposed_ = false;
    ::cs::String name_;
};

// ---- states ----------------------------------------------------------------------------------------------------

class BlendState : public xg::GraphicsResource
{
public:
    BlendState() {}
    BlendState(Blend colorSrc, Blend colorDst, Blend alphaSrc, Blend alphaDst)
        : colorSrc_(colorSrc), colorDst_(colorDst), alphaSrc_(alphaSrc), alphaDst_(alphaDst) {}

    static inline ::cs::Ref<xg::BlendState> AlphaBlend = ::cs::New<xg::BlendState>(Blend::One, Blend::InverseSourceAlpha, Blend::One, Blend::InverseSourceAlpha);
    static inline ::cs::Ref<xg::BlendState> Additive = ::cs::New<xg::BlendState>(Blend::SourceAlpha, Blend::One, Blend::SourceAlpha, Blend::One);
    static inline ::cs::Ref<xg::BlendState> NonPremultiplied = ::cs::New<xg::BlendState>(Blend::SourceAlpha, Blend::InverseSourceAlpha, Blend::SourceAlpha, Blend::InverseSourceAlpha);
    static inline ::cs::Ref<xg::BlendState> Opaque = ::cs::New<xg::BlendState>(Blend::One, Blend::Zero, Blend::One, Blend::Zero);

    Blend ColorSourceBlend() { return colorSrc_; }
    void SetColorSourceBlend(Blend v) { colorSrc_ = v; }
    Blend ColorDestinationBlend() { return colorDst_; }
    void SetColorDestinationBlend(Blend v) { colorDst_ = v; }
    Blend AlphaSourceBlend() { return alphaSrc_; }
    void SetAlphaSourceBlend(Blend v) { alphaSrc_ = v; }
    Blend AlphaDestinationBlend() { return alphaDst_; }
    void SetAlphaDestinationBlend(Blend v) { alphaDst_ = v; }

private:
    friend class xg::GraphicsDevice;
    Blend colorSrc_ = Blend::One, colorDst_ = Blend::Zero, alphaSrc_ = Blend::One, alphaDst_ = Blend::Zero;
};

class DepthStencilState : public xg::GraphicsResource
{
public:
    DepthStencilState() {}
    DepthStencilState(bool enable, bool write) : enable_(enable), write_(write) {}

    static inline ::cs::Ref<xg::DepthStencilState> Default = ::cs::New<xg::DepthStencilState>(true, true);
    static inline ::cs::Ref<xg::DepthStencilState> DepthRead = ::cs::New<xg::DepthStencilState>(true, false);
    static inline ::cs::Ref<xg::DepthStencilState> None = ::cs::New<xg::DepthStencilState>(false, false);

    bool DepthBufferEnable() { return enable_; }
    void SetDepthBufferEnable(bool v) { enable_ = v; }
    bool DepthBufferWriteEnable() { return write_; }
    void SetDepthBufferWriteEnable(bool v) { write_ = v; }
    CompareFunction DepthBufferFunction() { return func_; }
    void SetDepthBufferFunction(CompareFunction v) { func_ = v; }

private:
    friend class xg::GraphicsDevice;
    bool enable_ = true, write_ = true;
    CompareFunction func_ = CompareFunction::LessEqual;
};

class RasterizerState : public xg::GraphicsResource
{
public:
    RasterizerState() {}
    explicit RasterizerState(xg::CullMode cull) : cull_(cull) {}

    static inline ::cs::Ref<xg::RasterizerState> CullNone = ::cs::New<xg::RasterizerState>(xg::CullMode::None);
    static inline ::cs::Ref<xg::RasterizerState> CullClockwise = ::cs::New<xg::RasterizerState>(xg::CullMode::CullClockwiseFace);
    static inline ::cs::Ref<xg::RasterizerState> CullCounterClockwise = ::cs::New<xg::RasterizerState>(xg::CullMode::CullCounterClockwiseFace);

    xg::CullMode CullMode() { return cull_; }
    void SetCullMode(xg::CullMode v) { cull_ = v; }
    xg::FillMode FillMode() { return fill_; }
    void SetFillMode(xg::FillMode v) { fill_ = v; }

private:
    friend class xg::GraphicsDevice;
    xg::CullMode cull_ = xg::CullMode::CullCounterClockwiseFace;
    xg::FillMode fill_ = xg::FillMode::Solid;
};

class SamplerState : public xg::GraphicsResource
{
public:
    SamplerState() {}
    SamplerState(bool linear, bool wrap) : linear_(linear), wrap_(wrap) {}

    static inline ::cs::Ref<xg::SamplerState> LinearClamp = ::cs::New<xg::SamplerState>(true, false);
    static inline ::cs::Ref<xg::SamplerState> LinearWrap = ::cs::New<xg::SamplerState>(true, true);
    static inline ::cs::Ref<xg::SamplerState> PointClamp = ::cs::New<xg::SamplerState>(false, false);
    static inline ::cs::Ref<xg::SamplerState> PointWrap = ::cs::New<xg::SamplerState>(false, true);

    bool IsLinear() const { return linear_; }
    bool IsWrap() const { return wrap_; }

private:
    bool linear_ = true, wrap_ = false;
};

class SamplerStateCollection : public virtual ::cs::Object
{
public:
    SamplerStateCollection() {}
    ::cs::Ref<xg::SamplerState> get_Item(int32_t index);
    void set_Item(int32_t index, const ::cs::Ref<xg::SamplerState>& value);

private:
    ::cs::Ref<xg::SamplerState> slots_[4];
};

// ---- device-level value types ----------------------------------------------------------------------------------

struct Viewport
{
    int32_t X{}, Y{}, Width{}, Height{};
    float MinDepth = 0.0f, MaxDepth = 1.0f;

    Viewport() = default;
    Viewport(int32_t x, int32_t y, int32_t w, int32_t h) : X(x), Y(y), Width(w), Height(h) {}
    explicit Viewport(const xf::Rectangle& r) : X(r.X), Y(r.Y), Width(r.Width), Height(r.Height) {}

    xf::Rectangle Bounds() const { return {X, Y, Width, Height}; }
    bool Equals(const Viewport& o) const
    {
        return X == o.X && Y == o.Y && Width == o.Width && Height == o.Height && MinDepth == o.MinDepth && MaxDepth == o.MaxDepth;
    }
    int32_t GetHashCode() const { return X ^ Y ^ Width ^ Height; }
};

class DisplayMode : public virtual ::cs::Object
{
public:
    DisplayMode() {}
    DisplayMode(int32_t w, int32_t h) : width_(w), height_(h) {}
    int32_t Width() { return width_; }
    int32_t Height() { return height_; }

private:
    int32_t width_ = 0, height_ = 0;
};

class GraphicsAdapter : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    GraphicsAdapter() {}
    void Dispose() override {}
    static ::cs::Ref<xg::GraphicsAdapter> DefaultAdapter();
    ::cs::Ref<xg::DisplayMode> CurrentDisplayMode();
};

class PresentationParameters : public virtual ::cs::Object
{
public:
    PresentationParameters() {}
    int32_t BackBufferWidth() { return width_; }
    void SetBackBufferWidth(int32_t v) { width_ = v; }
    int32_t BackBufferHeight() { return height_; }
    void SetBackBufferHeight(int32_t v) { height_ = v; }

private:
    int32_t width_ = 800, height_ = 480;
};

// ---- vertices --------------------------------------------------------------------------------------------------

struct VertexPositionColor
{
    xf::Vector3 Position{};
    xf::Color Color{};

    VertexPositionColor() = default;
    VertexPositionColor(const xf::Vector3& p, const xf::Color& c) : Position(p), Color(c) {}
    bool Equals(const VertexPositionColor& o) const { return Position.Equals(o.Position) && Color.Equals(o.Color); }
    int32_t GetHashCode() const { return Position.GetHashCode() ^ Color.GetHashCode(); }
};

struct VertexPositionColorTexture
{
    xf::Vector3 Position{};
    xf::Color Color{};
    xf::Vector2 TextureCoordinate{};

    VertexPositionColorTexture() = default;
    VertexPositionColorTexture(const xf::Vector3& p, const xf::Color& c, const xf::Vector2& uv)
        : Position(p), Color(c), TextureCoordinate(uv) {}
    bool Equals(const VertexPositionColorTexture& o) const
    {
        return Position.Equals(o.Position) && Color.Equals(o.Color) && TextureCoordinate.Equals(o.TextureCoordinate);
    }
    int32_t GetHashCode() const { return Position.GetHashCode() ^ Color.GetHashCode(); }
};

// Where position, colour and texture coordinate sit in a vertex (offset -1: absent).
struct VertexLayout
{
    int stride, position, color, texCoord;
};

template <class T>
constexpr VertexLayout LayoutOf()
{
    if constexpr (std::is_same_v<T, VertexPositionColorTexture>)
        return {int(sizeof(T)), int(offsetof(T, Position)), int(offsetof(T, Color)), int(offsetof(T, TextureCoordinate))};
    else if constexpr (std::is_same_v<T, VertexPositionColor>)
        return {int(sizeof(T)), int(offsetof(T, Position)), int(offsetof(T, Color)), -1};
    else
    {
        static_assert(sizeof(T) == 0, "unsupported vertex type");
        return {};
    }
}

class VertexDeclaration : public xg::GraphicsResource
{
public:
    VertexDeclaration() {}
    void Dispose() override { GraphicsResource::Dispose(); }
};

class VertexBuffer : public xg::GraphicsResource
{
public:
    VertexBuffer() {}
    VertexBuffer(const ::cs::Ref<xg::GraphicsDevice>&, const ::cs::Ref<xg::VertexDeclaration>&, int32_t, BufferUsage) {}
    void Dispose() override { GraphicsResource::Dispose(); }
};

class IndexBuffer : public xg::GraphicsResource
{
public:
    IndexBuffer() {}
    IndexBuffer(const ::cs::Ref<xg::GraphicsDevice>&, IndexElementSize, int32_t, BufferUsage) {}
    void Dispose() override { GraphicsResource::Dispose(); }
};

// ---- textures --------------------------------------------------------------------------------------------------

class Texture : public xg::GraphicsResource
{
public:
    Texture() {}
    SurfaceFormat Format() { return format_; }
    unsigned GlHandle() const { return handle_; }

protected:
    SurfaceFormat format_ = SurfaceFormat::Color;
    unsigned handle_ = 0;
};

class Texture2D : public xg::Texture
{
public:
    Texture2D() {}
    Texture2D(const ::cs::Ref<xg::GraphicsDevice>& device, int32_t width, int32_t height, bool mipMap, SurfaceFormat format);
    ~Texture2D() override;
    void Dispose() override;

    // PNG, JPEG or BMP.
    static ::cs::Ref<xg::Texture2D> FromStream(const ::cs::Ref<xg::GraphicsDevice>& device, const ::cs::Ref<::cs::Stream>& stream);

    int32_t Width() { return width_; }
    int32_t Height() { return height_; }
    xf::Rectangle Bounds() { return {0, 0, width_, height_}; }

    template <class T>
    void SetData(const ::cs::Ref<::cs::Array<T>>& data)
    {
        SetDataBytes(0, data->begin(), size_t(data->Length()) * sizeof(T));
    }
    template <class T>
    void GetData(const ::cs::Ref<::cs::Array<T>>& data)
    {
        GetDataBytes(data->begin(), size_t(data->Length()) * sizeof(T));
    }

    // Uploads mip level `level` in the texture's own format (compressed data included).
    void SetDataBytes(int level, const void* bytes, size_t size);
    void GetDataBytes(void* bytes, size_t size);

    // The GL texture, made and filled first if the texture was created or written on another thread. Main thread only.
    unsigned GlHandle();

protected:
    void Create(int32_t width, int32_t height, SurfaceFormat format, int levels);

    int32_t width_ = 0, height_ = 0;
    int levels_ = 1;

private:
    // XNA lets any thread create and fill textures, and the game's resource loader does. GL calls stay on the main
    // thread (Mesa's nouveau driver on Switch is not safe with contexts on two threads), so a texture made elsewhere
    // keeps its pixels here until the main thread first draws with it.
    struct Pending
    {
        bool create = false;
        std::vector<uint8_t> data;
    };
    void CreateGl();
    void Upload(const void* bytes);
    void RealizeLocked();
    size_t DataSize() const;

    std::unique_ptr<Pending> pending_;
    std::mutex mutex_;
};

class RenderTarget2D : public xg::Texture2D
{
public:
    RenderTarget2D() {}
    RenderTarget2D(const ::cs::Ref<xg::GraphicsDevice>& device, int32_t width, int32_t height);
    RenderTarget2D(const ::cs::Ref<xg::GraphicsDevice>& device, int32_t width, int32_t height, bool mipMap,
                   SurfaceFormat format, DepthFormat depth);
    ~RenderTarget2D() override;
    void Dispose() override;
    unsigned Framebuffer() const { return fbo_; }

private:
    void CreateTarget(DepthFormat depth);
    unsigned fbo_ = 0, depthRb_ = 0;
};

class Texture3D : public xg::Texture
{
public:
    Texture3D() {}
    void Dispose() override { GraphicsResource::Dispose(); }
};

class TextureCube : public xg::Texture
{
public:
    TextureCube() {}
    void Dispose() override { GraphicsResource::Dispose(); }
};

struct RenderTargetBinding
{
    ::cs::Ref<xg::Texture> RenderTarget;

    RenderTargetBinding() = default;
    RenderTargetBinding(const ::cs::Ref<xg::RenderTarget2D>& rt) : RenderTarget(rt) {}
    bool Equals(const RenderTargetBinding& o) const { return RenderTarget == o.RenderTarget; }
    int32_t GetHashCode() const { return int32_t(reinterpret_cast<uintptr_t>(RenderTarget.get())); }
};

// ---- effects ---------------------------------------------------------------------------------------------------

class Effect;

class EffectPass : public virtual ::cs::Object
{
public:
    EffectPass() {}
    explicit EffectPass(xg::Effect* effect) : effect_(effect) {}
    void Apply();

private:
    xg::Effect* effect_ = nullptr;
};

class EffectPassCollection : public virtual ::cs::Object, public virtual ::System::Collections::Generic::IEnumerable<::cs::Ref<xg::EffectPass>>
{
public:
    EffectPassCollection() {}
    explicit EffectPassCollection(::cs::Ref<xg::EffectPass> pass) : pass_(std::move(pass)) {}
    ::cs::Ref<xg::EffectPass>* begin() { return &pass_; }
    ::cs::Ref<xg::EffectPass>* end() { return &pass_ + 1; }

private:
    ::cs::Ref<xg::EffectPass> pass_;
};

class EffectTechnique : public virtual ::cs::Object
{
public:
    EffectTechnique() {}
    explicit EffectTechnique(::cs::Ref<xg::EffectPassCollection> passes) : passes_(std::move(passes)) {}
    ::cs::Ref<xg::EffectPassCollection> Passes() { return passes_; }

private:
    ::cs::Ref<xg::EffectPassCollection> passes_;
};

class Effect : public xg::GraphicsResource
{
public:
    Effect() {}
    void Dispose() override { GraphicsResource::Dispose(); }
    ::cs::Ref<xg::EffectTechnique> CurrentTechnique() { return technique_; }
    void SetCurrentTechnique(const ::cs::Ref<xg::EffectTechnique>& v) { technique_ = v; }
    virtual void ApplyPass() {}

protected:
    ::cs::Ref<xg::EffectTechnique> technique_;
};

class BasicEffect : public xg::Effect
{
public:
    BasicEffect() {}
    explicit BasicEffect(const ::cs::Ref<xg::GraphicsDevice>& device);
    void Dispose() override { Effect::Dispose(); }

    xf::Matrix World() { return world_; }
    void SetWorld(const xf::Matrix& v) { world_ = v; }
    xf::Matrix View() { return view_; }
    void SetView(const xf::Matrix& v) { view_ = v; }
    xf::Matrix Projection() { return projection_; }
    void SetProjection(const xf::Matrix& v) { projection_ = v; }
    ::cs::Ref<xg::Texture2D> Texture() { return texture_; }
    void SetTexture(const ::cs::Ref<xg::Texture2D>& v) { texture_ = v; }
    bool TextureEnabled() { return textureEnabled_; }
    void SetTextureEnabled(bool v) { textureEnabled_ = v; }
    bool VertexColorEnabled() { return vertexColorEnabled_; }
    void SetVertexColorEnabled(bool v) { vertexColorEnabled_ = v; }

    void ApplyPass() override;

private:
    xf::Matrix world_ = xf::Matrix::Identity(), view_ = xf::Matrix::Identity(), projection_ = xf::Matrix::Identity();
    ::cs::Ref<xg::Texture2D> texture_;
    bool textureEnabled_ = false, vertexColorEnabled_ = false;
};

// ---- device ----------------------------------------------------------------------------------------------------

class GraphicsDevice : public virtual ::cs::Object, public virtual ::cs::IDisposable
{
public:
    GraphicsDevice();
    ~GraphicsDevice() override;
    void Dispose() override {}

    // The device of the running game (created by GraphicsDeviceManager once the GL context exists).
    static xg::GraphicsDevice* Current();

    ::cs::Ref<xg::PresentationParameters> PresentationParameters() { return presentation_; }
    ::cs::Ref<xg::BlendState> BlendState() { return blend_; }
    void SetBlendState(const ::cs::Ref<xg::BlendState>& v) { blend_ = v; }
    ::cs::Ref<xg::DepthStencilState> DepthStencilState() { return depth_; }
    void SetDepthStencilState(const ::cs::Ref<xg::DepthStencilState>& v) { depth_ = v; }
    ::cs::Ref<xg::RasterizerState> RasterizerState() { return rasterizer_; }
    void SetRasterizerState(const ::cs::Ref<xg::RasterizerState>& v) { rasterizer_ = v; }
    ::cs::Ref<xg::SamplerStateCollection> SamplerStates() { return samplers_; }
    xg::Viewport Viewport() { return viewport_; }
    void SetViewport(const xg::Viewport& v);

    void Clear(const xf::Color& color);
    void SetRenderTarget(const ::cs::Ref<xg::RenderTarget2D>& target);
    ::cs::Ref<::cs::Array<xg::RenderTargetBinding>> GetRenderTargets();

    template <class T>
    void DrawUserPrimitives(PrimitiveType type, const ::cs::Ref<::cs::Array<T>>& vertices, int32_t offset, int32_t count)
    {
        DrawUser(type, LayoutOf<T>(), vertices->begin() + offset, VertexCount(type, count), nullptr, 0);
    }
    template <class T>
    void DrawUserIndexedPrimitives(PrimitiveType type, const ::cs::Ref<::cs::Array<T>>& vertices, int32_t vertexOffset,
                                   int32_t numVertices, const ::cs::Ref<::cs::Array<int16_t>>& indices, int32_t indexOffset,
                                   int32_t primitiveCount)
    {
        DrawUser(type, LayoutOf<T>(), vertices->begin() + vertexOffset, numVertices,
                 indices->begin() + indexOffset, VertexCount(type, primitiveCount));
    }

    // ---- used by the rest of the XNA layer ----
    // Back buffer size in pixels; the platform layer updates it when the window changes.
    void ResizeBackBuffer(int32_t width, int32_t height);
    // Program state for the next draw: matrix, texture (null: untextured) and whether vertex colours are used.
    void SetEffectState(const xf::Matrix& worldViewProjection, xg::Texture2D* texture, bool vertexColor);
    // The current target's size (back buffer or render target).
    int32_t TargetWidth() const;
    int32_t TargetHeight() const;
    bool RenderingToTarget() const { return target_ != nullptr; }

private:
    static int32_t VertexCount(PrimitiveType type, int32_t primitives);
    void DrawUser(PrimitiveType type, const VertexLayout& layout, const void* vertices, int32_t vertexCount,
                  const int16_t* indices, int32_t indexCount);
    void ApplyState();
    void ApplyViewport();

    ::cs::Ref<xg::PresentationParameters> presentation_;
    ::cs::Ref<xg::BlendState> blend_;
    ::cs::Ref<xg::DepthStencilState> depth_;
    ::cs::Ref<xg::RasterizerState> rasterizer_;
    ::cs::Ref<xg::SamplerStateCollection> samplers_;
    ::cs::Ref<xg::RenderTarget2D> target_;
    xg::Viewport viewport_;

    struct Program
    {
        unsigned id = 0;
        int matrix = -1, texture = -1, fixup = -1;
    };
    Program programs_[2];  // [0] colour only, [1] textured
    unsigned vao_ = 0, vbo_ = 0, ibo_ = 0;
    unsigned samplerObjects_[4] = {};  // point/linear x clamp/wrap
    xf::Matrix effectMatrix_ = xf::Matrix::Identity();
    xg::Texture2D* effectTexture_ = nullptr;
    bool effectVertexColor_ = true;
};

// ---- sprite batch ----------------------------------------------------------------------------------------------

class SpriteBatch : public xg::GraphicsResource
{
public:
    SpriteBatch() {}
    explicit SpriteBatch(const ::cs::Ref<xg::GraphicsDevice>& device);
    void Dispose() override { GraphicsResource::Dispose(); }

    void Begin(SpriteSortMode sortMode, const ::cs::Ref<xg::BlendState>& blend, const ::cs::Ref<xg::SamplerState>& sampler,
               const ::cs::Ref<xg::DepthStencilState>& depth, const ::cs::Ref<xg::RasterizerState>& rasterizer,
               const ::cs::Ref<xg::Effect>& effect, const ::cs::Nullable<xf::Matrix>& transform);
    void Draw(const ::cs::Ref<xg::Texture2D>& texture, const xf::Rectangle& destination, const xf::Color& color);
    void Draw(const ::cs::Ref<xg::Texture2D>& texture, const xf::Rectangle& destination, const ::cs::Nullable<xf::Rectangle>& source,
              const xf::Color& color);
    void End();

private:
    struct Item
    {
        ::cs::Ref<xg::Texture2D> texture;
        xf::Rectangle dest;
        xf::Color color;
        float u0 = 0, v0 = 0, u1 = 1, v1 = 1;  // texture coordinates of the source rectangle
    };
    ::cs::Ref<xg::GraphicsDevice> device_;
    std::vector<Item> items_;
    ::cs::Ref<xg::BlendState> blend_;
    ::cs::Ref<xg::SamplerState> sampler_;
    ::cs::Ref<xg::DepthStencilState> depth_;
    ::cs::Ref<xg::RasterizerState> rasterizer_;
    xf::Matrix transform_ = xf::Matrix::Identity();
    bool begun_ = false;
};

class SpriteFont : public virtual ::cs::Object
{
public:
    SpriteFont() {}
};

}  // namespace Microsoft::Xna::Framework::Graphics
