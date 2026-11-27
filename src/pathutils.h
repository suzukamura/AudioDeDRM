// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

class QDir;

namespace util {

// Returns true when the file name looks like a Kugou container, including the
// double-extension form used by newer clients (song.kgm.mp3, song.kgm.flac,
// song.kpm.flac, ...).  The actual container is still validated by magic bytes.
bool hasKugouSuffix(const QString &fileName);

// Builds the output base name for a decrypted file: removes the Kugou
// container extension and appends "-dedrm".
//   song.kgm        -> song-dedrm
//   song.kgm.mp3    -> song-dedrm
//   song.kgm.flac   -> song-dedrm
QString decryptedBaseName(const QString &fileName);

// Returns a non-existing path inside `dir` for the decoded audio.  When
// `overwrite` is false and the preferred name exists, "-2", "-3", ... are
// appended until a free name is found (song-dedrm-2.mp3, ...).
QString uniqueFilePath(const QDir &dir, const QString &baseName, const QString &extension,
                       bool overwrite);

} // namespace util
