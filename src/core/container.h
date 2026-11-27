// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace dedrm {

// Containers that AudioDeDRM knows about.  Only Kgm/Vpr are implemented today;
// Ncm/Qmc are detected so the UI can report a precise "planned" message.
enum class Container {
    Unknown,
    Kgm,
    Vpr,
    Ncm,
    Qmc,
};

// Detects the container from magic bytes first, then from the file extension
// for formats that do not have a reliable magic (QMC).
Container detectContainer(std::span<const std::uint8_t> data,
                          std::string_view fileName = {}) noexcept;

const char *containerName(Container container) noexcept;

// True for NCM/QMC: recognized but not decryptable yet.
bool isPlanned(Container container) noexcept;

// User-facing message for planned formats.
std::string plannedMessage(Container container);

} // namespace dedrm
