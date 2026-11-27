// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/container.h"

#include "core/kgmtables.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <iterator>

namespace dedrm {
namespace {

constexpr std::array<std::uint8_t, 8> kNcmMagic{
    0x43, 0x54, 0x45, 0x4E, 0x46, 0x44, 0x41, 0x4D, // "CTENFDAM"
};

bool startsWith(std::span<const std::uint8_t> data, const std::uint8_t *magic,
                std::size_t size) noexcept
{
    return data.size() >= size && std::memcmp(data.data(), magic, size) == 0;
}

std::string lowerExtension(std::string_view fileName)
{
    const std::size_t dot = fileName.find_last_of('.');
    if (dot == std::string_view::npos || dot + 1 >= fileName.size())
        return {};
    std::string extension(fileName.substr(dot + 1));
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

bool isQmcExtension(const std::string &extension) noexcept
{
    // QQ Music / Moo / TKM variants handled by unlock-music's QMC module.
    static constexpr const char *kExtensions[] = {
        "qmc",     "qmc0",    "qmc2",   "qmc3",    "qmcflac", "qmcogg", "tkm",
        "mflac",   "mflac0",  "mgg",    "mgg0",    "mgg1",    "mggl",
        "bkcmp3",  "bkcflac", "bkcogg", "666c6163", "6d7033", "6f6767", "6d3461",
        "776176",
    };
    return std::any_of(std::begin(kExtensions), std::end(kExtensions),
                       [&](const char *candidate) { return extension == candidate; });
}

} // namespace

Container detectContainer(std::span<const std::uint8_t> data, std::string_view fileName) noexcept
{
    if (startsWith(data, kgm::kKgmHeader.data(), kgm::kKgmHeader.size()))
        return Container::Kgm;
    if (startsWith(data, kgm::kVprHeader.data(), kgm::kVprHeader.size()))
        return Container::Vpr;
    if (startsWith(data, kNcmMagic.data(), kNcmMagic.size()))
        return Container::Ncm;

    if (isQmcExtension(lowerExtension(fileName)))
        return Container::Qmc;

    return Container::Unknown;
}

const char *containerName(Container container) noexcept
{
    switch (container) {
    case Container::Kgm:
        return "KGM";
    case Container::Vpr:
        return "VPR";
    case Container::Ncm:
        return "NCM";
    case Container::Qmc:
        return "QMC";
    case Container::Unknown:
        break;
    }
    return "Unknown";
}

bool isPlanned(Container container) noexcept
{
    return container == Container::Ncm || container == Container::Qmc;
}

std::string plannedMessage(Container container)
{
    switch (container) {
    case Container::Ncm:
        return "已识别为网易云 NCM，解密功能尚未实现（已预留格式入口）";
    case Container::Qmc:
        return "已识别为 QQ 音乐 QMC，解密功能尚未实现（已预留格式入口）";
    default:
        break;
    }
    return {};
}

} // namespace dedrm
