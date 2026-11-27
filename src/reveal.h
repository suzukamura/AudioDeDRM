// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Opens the default file manager and selects `path` when the desktop supports
// org.freedesktop.FileManager1; otherwise opens the containing directory.
bool revealInFileManager(const QString &path);
