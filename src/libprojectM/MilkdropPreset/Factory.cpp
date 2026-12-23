#include "Factory.hpp"

#include "DoublePreset.hpp"
#include "IdlePreset.hpp"
#include "MilkdropPreset.hpp"
#include "PresetFileParser.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace libprojectM {
namespace MilkdropPreset {

std::string Factory::supportedExtensions() const
{
    return ".milk .prjm .milk2";
}

std::unique_ptr<::libprojectM::Preset> Factory::LoadPresetFromFile(const std::string& filename)
{
    std::string path;
    auto protocol = PresetFactory::Protocol(filename, path);
    if (protocol == "idle")
    {
        return IdlePresets::allocate();
    }
    else if (protocol == "" || protocol == "file")
    {
        std::ifstream stream(path, std::ios::binary);
        std::string text;
        if (!PresetFileParser::ReadText(stream, text))
        {
            throw std::runtime_error("Could not read preset file \"" + path + "\"");
        }
        if (auto parts = DoublePreset::Split(text))
        {
            auto preset = std::make_unique<DoublePreset>(*parts);
            preset->SetFilename(path.substr(path.find_last_of("/\\") + 1));
            return preset;
        }
        return std::make_unique<MilkdropPreset>(path);
    }
    else
    {
        // ToDO: Throw unsupported protocol exception instead to provide more information.
        return nullptr;
    }
}

std::unique_ptr<Preset> Factory::LoadPresetFromStream(std::istream& data)
{
    std::string text;
    if (!PresetFileParser::ReadText(data, text))
    {
        throw std::runtime_error("Could not read preset data");
    }
    if (auto parts = DoublePreset::Split(text))
    {
        return std::make_unique<DoublePreset>(*parts);
    }
    std::istringstream stream(text);
    return std::make_unique<MilkdropPreset>(stream);
}

} // namespace MilkdropPreset
} // namespace libprojectM
