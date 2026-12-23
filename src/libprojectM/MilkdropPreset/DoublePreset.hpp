#pragma once

#include "Preset.hpp"
#include "Renderer/Framebuffer.hpp"
#include "Renderer/RenderItem.hpp"
#include "Renderer/Sampler.hpp"
#include "Renderer/Shader.hpp"

namespace libprojectM {
namespace MilkdropPreset {

class MilkdropPreset;

class DoublePreset : public Preset
{
public:
    struct Parts
    {
        std::string presetA;
        std::string presetB;
        int blendPattern{0};
        float blendAlpha{0.5f};
        int blendDirection{0};
    };

    static auto Split(const std::string& text) -> std::unique_ptr<Parts>;

    explicit DoublePreset(const Parts& parts);
    ~DoublePreset() override;

    void Initialize(const Renderer::RenderContext& renderContext) override;
    void RenderFrame(const Audio::FrameAudioData& audioData, const Renderer::RenderContext& renderContext) override;
    auto OutputTexture() const -> std::shared_ptr<Renderer::Texture> override;
    void DrawInitialImage(const std::shared_ptr<Renderer::Texture>& image, const Renderer::RenderContext& renderContext) override;

private:
    class Quad : public Renderer::RenderItem
    {
    public:
        Quad();
        void InitVertexAttrib() override;
        void Draw() const;
    };

    std::unique_ptr<MilkdropPreset> m_presetA;
    std::unique_ptr<MilkdropPreset> m_presetB;
    int m_blendPattern{0};
    float m_blendAlpha{0.5f};
    int m_blendDirection{0};
    Renderer::Framebuffer m_framebuffer;
    Renderer::Shader m_shader;
    std::unique_ptr<Quad> m_mesh;
    std::shared_ptr<Renderer::Sampler> m_sampler;
};

} // namespace MilkdropPreset
} // namespace libprojectM
