#include "DoublePreset.hpp"

#include "MilkdropPreset.hpp"
#include "Utils.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <stdexcept>

namespace libprojectM {
namespace MilkdropPreset {
namespace {

#ifdef USE_GLES
constexpr char shaderVersion[] = "#version 300 es\nprecision mediump float;\n";
#else
constexpr char shaderVersion[] = "#version 330\n";
#endif

constexpr char blendVertexShader[] = R"(
layout(location = 0) in vec2 position;
out vec2 uv;

void main()
{
    gl_Position = vec4(position, 0.0, 1.0);
    uv = position * 0.5 + 0.5;
}
)";

constexpr char blendFragmentShader[] = R"(
in vec2 uv;
out vec4 color;
uniform sampler2D iChannel0;
uniform sampler2D iChannel1;
uniform int u_pattern;
uniform float u_alpha;
uniform int u_direction;

float wipe(float position)
{
    if (u_direction != 0)
        position = 1.0 - position;
    return u_alpha >= 1.0 ? 1.0 : 1.0 - step(u_alpha, position);
}

void main()
{
    vec3 a = texture(iChannel0, uv).rgb;
    vec3 b = texture(iChannel1, uv).rgb;
    vec3 effect = b;
    float alpha = u_alpha;
    switch (u_pattern)
    {
        case 1: effect = a + b; break;
        case 2: effect = 1.0 - (1.0 - a) * (1.0 - b); break;
        case 3: effect = a * b; break;
        case 4: effect = abs(a - b); break;
        case 5: alpha = wipe(uv.x); break;
        case 6: alpha = wipe(uv.y); break;
        case 7: alpha = wipe(length(uv - 0.5) * sqrt(2.0)); break;
        case 8: alpha = wipe(1.0 - dot(b, vec3(0.2126, 0.7152, 0.0722))); break;
        case 9: effect = min(a, b); break;
        case 10: effect = max(a, b); break;
    }
    color = vec4(mix(a, effect, alpha), 1.0);
}
)";

auto LowerCase(std::string text) -> std::string
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) { return std::tolower(ch); });
    return text;
}

void ReadGlobalLine(const std::string& line, DoublePreset::Parts& parts, std::string& sharedHeader)
{
    const auto separator = line.find_first_of("= \t");
    if (separator == std::string::npos)
    {
        return;
    }
    const auto valueStart = line.find_first_not_of("= \t", separator);
    if (valueStart == std::string::npos)
    {
        return;
    }
    const auto lowerKey = LowerCase(line.substr(0, separator));
    const auto value = line.substr(valueStart);
    if (lowerKey == "milkdrop_preset_version" || lowerKey == "psversion" ||
        lowerKey == "psversion_warp" || lowerKey == "psversion_comp")
    {
        sharedHeader.append(Utils::ToUpper(lowerKey)).append("=").append(value).append("\n");
    }
    else if (lowerKey == "blend_pattern" || lowerKey == "mix_type" || lowerKey == "blend_type")
    {
        int pattern;
        if (std::istringstream{value} >> pattern)
        {
            parts.blendPattern = pattern;
        }
    }
    else if (lowerKey == "blend_alpha" || lowerKey == "mix_amount" || lowerKey == "blend_progress" || lowerKey == "preset_mix")
    {
        float alpha;
        if (std::istringstream{value} >> alpha && std::isfinite(alpha))
        {
            parts.blendAlpha = std::max(0.0f, std::min(alpha, 1.0f));
        }
    }
    else if (lowerKey == "blend_direction")
    {
        int direction;
        if (std::istringstream{value} >> direction)
        {
            parts.blendDirection = direction;
        }
    }
}

auto CreateSubPreset(const std::string& text) -> std::unique_ptr<MilkdropPreset>
{
    std::istringstream stream(text);
    return std::make_unique<MilkdropPreset>(stream);
}

} // namespace

auto DoublePreset::Split(const std::string& text) -> std::unique_ptr<Parts>
{
    auto parts = std::make_unique<Parts>();
    std::string sharedHeader;
    std::string* body = nullptr;
    bool foundA = false;
    bool foundB = false;

    auto start = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? size_t{3} : size_t{0};
    while (start < text.size())
    {
        const auto end = text.find_first_of("\r\n", start);
        const auto line = text.substr(start, end - start);
        start = end == std::string::npos ? text.size() : end + 1;
        if (end != std::string::npos && text[end] == '\r' && start < text.size() && text[start] == '\n')
        {
            ++start;
        }

        const auto trimmedLength = line.find_last_not_of(" \t") + 1;
        if (trimmedLength == 10 && line.front() == '[')
        {
            const auto header = LowerCase(line.substr(0, trimmedLength));
            if (header == "[preset00]")
            {
                body = &parts->presetA;
                foundA = true;
                continue;
            }
            if (header == "[preset01]")
            {
                body = &parts->presetB;
                foundB = true;
                continue;
            }
        }

        if (body != nullptr)
        {
            body->append(line).append("\n");
        }
        else
        {
            ReadGlobalLine(line, *parts, sharedHeader);
        }
    }

    if (!foundA || !foundB)
    {
        return nullptr;
    }
    if (parts->presetA.find_first_not_of(" \t\n") == std::string::npos ||
        parts->presetB.find_first_not_of(" \t\n") == std::string::npos)
    {
        throw std::runtime_error("MilkDrop double preset has an empty section");
    }

    // PresetFileParser keeps the first occurrence of a key.
    parts->presetA.append(sharedHeader);
    parts->presetB.append(sharedHeader);
    return parts;
}

DoublePreset::DoublePreset(const Parts& parts)
    : m_presetA(CreateSubPreset(parts.presetA))
    , m_presetB(CreateSubPreset(parts.presetB))
    , m_blendPattern((parts.blendPattern % 11 + 11) % 11)
    , m_blendAlpha(parts.blendAlpha)
    , m_blendDirection(parts.blendDirection)
{
}

DoublePreset::~DoublePreset() = default;

void DoublePreset::Initialize(const Renderer::RenderContext& renderContext)
{
    m_presetA->Initialize(renderContext);
    m_presetB->Initialize(renderContext);
    m_framebuffer.CreateColorAttachment(0, 0);
    m_framebuffer.SetSize(renderContext.viewportSizeX, renderContext.viewportSizeY);
    m_mesh = std::make_unique<Quad>();
    m_sampler = std::make_shared<Renderer::Sampler>(GL_CLAMP_TO_EDGE, GL_LINEAR);
    m_shader.CompileProgram(std::string(shaderVersion) + blendVertexShader,
                            std::string(shaderVersion) + blendFragmentShader);
}

void DoublePreset::RenderFrame(const Audio::FrameAudioData& audioData, const Renderer::RenderContext& renderContext)
{
    m_presetA->RenderFrame(audioData, renderContext);
    m_presetB->RenderFrame(audioData, renderContext);
    m_framebuffer.SetSize(renderContext.viewportSizeX, renderContext.viewportSizeY);
    m_framebuffer.BindDraw(0);
    glViewport(0, 0, renderContext.viewportSizeX, renderContext.viewportSizeY);
    glDisable(GL_BLEND);

    const auto textureA = m_presetA->OutputTexture();
    const auto textureB = m_presetB->OutputTexture();
    m_shader.Bind();
    textureA->Bind(0, m_sampler);
    textureB->Bind(1, m_sampler);
    m_shader.SetUniformInt("iChannel0", 0);
    m_shader.SetUniformInt("iChannel1", 1);
    m_shader.SetUniformInt("u_pattern", m_blendPattern);
    m_shader.SetUniformFloat("u_alpha", m_blendAlpha);
    m_shader.SetUniformInt("u_direction", m_blendDirection);
    m_mesh->Draw();
    textureB->Unbind(1);
    textureA->Unbind(0);
    Renderer::Sampler::Unbind(1);
    Renderer::Sampler::Unbind(0);
    Renderer::Shader::Unbind();
    Renderer::Framebuffer::Unbind();
}

auto DoublePreset::OutputTexture() const -> std::shared_ptr<Renderer::Texture>
{
    return m_framebuffer.GetColorAttachmentTexture(0, 0);
}

void DoublePreset::DrawInitialImage(const std::shared_ptr<Renderer::Texture>& image, const Renderer::RenderContext& renderContext)
{
    m_presetA->DrawInitialImage(image, renderContext);
    m_presetB->DrawInitialImage(image, renderContext);
}

DoublePreset::Quad::Quad()
{
    Init();
}

void DoublePreset::Quad::InitVertexAttrib()
{
    static const std::array<Point, 4> points{{{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}}};
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Point), reinterpret_cast<void*>(offsetof(Point, x)));
    glBufferData(GL_ARRAY_BUFFER, sizeof(points), points.data(), GL_STATIC_DRAW);
}

void DoublePreset::Quad::Draw() const
{
    glBindVertexArray(m_vaoID);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
}

} // namespace MilkdropPreset
} // namespace libprojectM
