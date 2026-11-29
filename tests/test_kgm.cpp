// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/container.h"
#include "core/kgmdecryptor.h"
#include "core/ncm/ncmdecryptor.h"
#include "core/qmc/qmcdecryptor.h"
#include "core/qishui/qishui.h"
#include "core/kgmtables.h"
#include "maskloader.h"
#include "pathutils.h"

#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

#define CHECK(condition)                                                                         \
    do {                                                                                         \
        if (!(condition)) {                                                                      \
            std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #condition);            \
            ++g_failures;                                                                        \
        }                                                                                        \
    } while (0)

std::uint8_t fold(std::uint8_t value)
{
    return static_cast<std::uint8_t>(value ^ ((value & 0x0F) << 4));
}

std::vector<std::uint8_t> readFixture(const char *relativePath)
{
    QFile file(QString::fromUtf8(TEST_DATA_DIR) + QLatin1Char('/')
               + QString::fromLatin1(relativePath));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray bytes = file.readAll();
    return std::vector<std::uint8_t>(bytes.begin(), bytes.end());
}

std::vector<std::uint8_t> pattern(std::size_t size, std::uint8_t seed)
{
    std::vector<std::uint8_t> data(size);
    for (std::size_t i = 0; i < size; ++i)
        data[i] = static_cast<std::uint8_t>(seed + (i * 31u) + (i >> 3));
    return data;
}

// Builds a KGM/VPR container.  This is the exact inverse of the decryption
// routine, used to obtain reference ciphertext for round-trip tests.
std::vector<std::uint8_t> makeContainer(std::span<const std::uint8_t> audio,
                                        const kgm::MaskTable &mask, bool vpr,
                                        std::uint32_t headerLength = 0x400)
{
    std::vector<std::uint8_t> container(headerLength + audio.size(), 0);
    const auto &magic = vpr ? kgm::kVprHeader : kgm::kKgmHeader;
    std::memcpy(container.data(), magic.data(), magic.size());

    container[0x10] = static_cast<std::uint8_t>(headerLength & 0xFF);
    container[0x11] = static_cast<std::uint8_t>((headerLength >> 8) & 0xFF);
    container[0x12] = static_cast<std::uint8_t>((headerLength >> 16) & 0xFF);
    container[0x13] = static_cast<std::uint8_t>((headerLength >> 24) & 0xFF);

    // 16 bytes stored in the file, plus a trailing zero (see the decryptor).
    std::array<std::uint8_t, 17> key{};
    for (std::size_t k = 0; k + 1 < key.size(); ++k)
        key[k] = static_cast<std::uint8_t>(0x40 + 7 * k);
    std::memcpy(container.data() + 0x1C, key.data(), key.size() - 1);

    for (std::size_t i = 0; i < audio.size(); ++i) {
        const std::uint8_t maskByte =
            fold(static_cast<std::uint8_t>(kgm::kMaskPredefined[i % kgm::kMaskPredefined.size()]
                                           ^ mask.at(i)));
        std::uint8_t plain = audio[i];
        if (vpr)
            plain ^= kgm::kVprMaskDiff[i % kgm::kVprMaskDiff.size()];
        const std::uint8_t med = fold(static_cast<std::uint8_t>(plain ^ maskByte));
        container[headerLength + i] = static_cast<std::uint8_t>(key[i % key.size()] ^ med);
    }
    return container;
}

// Header-only container with arbitrary payload bytes (payload is not decrypted
// in the TooLarge test, so no mask access is required).
std::vector<std::uint8_t> makeRawContainer(std::size_t audioSize, bool vpr)
{
    std::vector<std::uint8_t> container(0x400 + audioSize, 0);
    const auto &magic = vpr ? kgm::kVprHeader : kgm::kKgmHeader;
    std::memcpy(container.data(), magic.data(), magic.size());
    container[0x10] = 0x00;
    container[0x11] = 0x04; // header length = 0x400
    return container;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    std::string error;
    const auto mask = loadEmbeddedMask(&error);
    CHECK(mask != nullptr);
    if (!mask) {
        std::fprintf(stderr, "cannot load embedded mask: %s\n", error.c_str());
        return 1;
    }
    CHECK(mask->size() == 4u * 1024u * 1024u);
    CHECK(mask->maxAudioBytes() == 64u * 1024u * 1024u);

    // The embedded mask must match the documented upstream file.
    QFile maskResource(QStringLiteral(":/kgm/kgm.mask"));
    CHECK(maskResource.open(QIODevice::ReadOnly));
    const QByteArray maskBytes = maskResource.readAll();
    CHECK(maskBytes.size() == 4 * 1024 * 1024);
    const QByteArray maskDigest =
        QCryptographicHash::hash(maskBytes, QCryptographicHash::Sha256).toHex();
    CHECK(maskDigest
          == QByteArrayLiteral(
              "bab00c803a80e1c48bf9b64ab40d12fcb37544e4e3e02faadaea73f76f498fc1"));

    const kgm::Decryptor decryptor(mask);

    // 1. Reject data without the container magic.
    const std::vector<std::uint8_t> garbage(128, 0xAB);
    kgm::Result result = decryptor.decrypt(garbage);
    CHECK(result.status == kgm::Status::NotKgm);

    // 2. MP3 round trip, including progress reporting.
    std::vector<std::uint8_t> mp3 = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 0};
    const auto mp3Body = pattern(5000, 0x5A);
    mp3.insert(mp3.end(), mp3Body.begin(), mp3Body.end());
    const auto kgmContainer = makeContainer(mp3, *mask, false);

    CHECK(kgm::Decryptor::looksLikeKgm(kgmContainer));
    CHECK(!kgm::Decryptor::looksLikeVpr(kgmContainer));

    int progressCalls = 0;
    std::uint64_t lastProgressDone = 0;
    result = decryptor.decrypt(
        kgmContainer,
        [&](std::uint64_t done, std::uint64_t total) {
            ++progressCalls;
            lastProgressDone = done;
            CHECK(done <= total);
        },
        {});
    CHECK(result.status == kgm::Status::Ok);
    CHECK(result.format == kgm::Format::Mp3);
    CHECK(result.audio == mp3);
    CHECK(progressCalls > 0);
    CHECK(lastProgressDone == mp3.size());

    // 3. FLAC round trip through a non-default header length.
    std::vector<std::uint8_t> flac = {'f', 'L', 'a', 'C'};
    const auto flacBody = pattern(9000, 0x11);
    flac.insert(flac.end(), flacBody.begin(), flacBody.end());
    const auto flacContainer = makeContainer(flac, *mask, false, 0x123);
    result = decryptor.decrypt(flacContainer);
    CHECK(result.status == kgm::Status::Ok);
    CHECK(result.format == kgm::Format::Flac);
    CHECK(result.audio == flac);

    // 4. VPR round trip (OGG payload).
    std::vector<std::uint8_t> ogg = {'O', 'g', 'g', 'S'};
    const auto oggBody = pattern(4096, 0x77);
    ogg.insert(ogg.end(), oggBody.begin(), oggBody.end());
    const auto vprContainer = makeContainer(ogg, *mask, true);
    CHECK(kgm::Decryptor::looksLikeVpr(vprContainer));
    result = decryptor.decrypt(vprContainer);
    CHECK(result.status == kgm::Status::Ok);
    CHECK(result.format == kgm::Format::Ogg);
    CHECK(result.audio == ogg);

    // 5. Format sniffing.
    const std::vector<std::uint8_t> aac = {0xFF, 0xF1, 0x50, 0x80};
    CHECK(kgm::Decryptor::sniffFormat(aac) == kgm::Format::Aac);
    const std::vector<std::uint8_t> m4a = {0, 0, 0, 0x20, 'f', 't', 'y', 'p',
                                           'M', '4', 'A', ' '};
    CHECK(kgm::Decryptor::sniffFormat(m4a) == kgm::Format::M4a);
    const std::vector<std::uint8_t> wav = {'R', 'I', 'F', 'F', 0, 0, 0, 0,
                                           'W', 'A', 'V', 'E'};
    CHECK(kgm::Decryptor::sniffFormat(wav) == kgm::Format::Wav);

    // 6. Recognisable container but unknown audio payload.
    const std::vector<std::uint8_t> unknownBody(2048, 0x00);
    const auto unknownContainer = makeContainer(unknownBody, *mask, false);
    result = decryptor.decrypt(unknownContainer);
    CHECK(result.status == kgm::Status::UnsupportedFormat);
    CHECK(result.format == kgm::Format::Unknown);

    // 7. Header length pointing past the end of the file.
    auto broken = makeContainer(mp3, *mask, false);
    broken[0x10] = 0xFF;
    broken[0x11] = 0xFF;
    broken[0x12] = 0xFF;
    broken[0x13] = 0x7F;
    result = decryptor.decrypt(broken);
    CHECK(result.status == kgm::Status::InvalidHeader);

    // 8. Cancellation is observed before doing any work.
    result = decryptor.decrypt(kgmContainer, {}, [] { return true; });
    CHECK(result.status == kgm::Status::Cancelled);

    // 9. Payload larger than the mask table can address.
    const std::vector<std::uint8_t> smallMaskBytes(256, 0x11);
    const auto smallMask = kgm::MaskTable::fromBytes(smallMaskBytes);
    CHECK(smallMask != nullptr);
    CHECK(smallMask && smallMask->maxAudioBytes() == 256u * 16u);
    const kgm::Decryptor smallDecryptor(smallMask);
    result = smallDecryptor.decrypt(makeRawContainer(5000, false));
    CHECK(result.status == kgm::Status::TooLarge);

    // 10. Mask table validation.
    const std::vector<std::uint8_t> tooSmall(4, 0x00);
    CHECK(kgm::MaskTable::fromBytes(tooSmall) == nullptr);

    // 11. Output naming for classic and double-extension Kugou files.
    CHECK(util::decryptedBaseName(QStringLiteral("song.kgm")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.kgm.mp3")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.kgm.flac")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.kpm.flac")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.kgma")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.vpr")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.flac")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.ncm")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.mflac")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.qmc0")) == QStringLiteral("song-dedrm"));
    CHECK(util::decryptedBaseName(QStringLiteral("song.bin")) == QStringLiteral("song-dedrm"));

    CHECK(util::hasSupportedSuffix(QStringLiteral("song.kgm")));
    CHECK(util::hasSupportedSuffix(QStringLiteral("song.kgm.mp3")));
    CHECK(util::hasSupportedSuffix(QStringLiteral("SONG.KGM.FLAC")));
    CHECK(util::hasSupportedSuffix(QStringLiteral("song.kpm.flac")));
    CHECK(util::hasSupportedSuffix(QStringLiteral("song.ncm")));
    CHECK(util::hasSupportedSuffix(QStringLiteral("song.mflac")));
    CHECK(util::hasSupportedSuffix(QStringLiteral("song.qmcflac")));
    CHECK(util::hasSupportedSuffix(QStringLiteral("song.bin")));
    CHECK(!util::hasSupportedSuffix(QStringLiteral("song.mp3")));

    QTemporaryDir temporaryDir;
    CHECK(temporaryDir.isValid());
    if (temporaryDir.isValid()) {
        const QDir dir(temporaryDir.path());
        QFile existing(dir.filePath(QStringLiteral("song-dedrm.mp3")));
        CHECK(existing.open(QIODevice::WriteOnly));
        existing.write("x");
        existing.close();

        CHECK(util::uniqueFilePath(dir, QStringLiteral("song-dedrm"), QStringLiteral("mp3"), false)
              == dir.filePath(QStringLiteral("song-dedrm-2.mp3")));
        CHECK(util::uniqueFilePath(dir, QStringLiteral("song-dedrm"), QStringLiteral("mp3"), true)
              == dir.filePath(QStringLiteral("song-dedrm.mp3")));
        CHECK(util::uniqueFilePath(dir, QStringLiteral("other-dedrm"), QStringLiteral("flac"),
                                   false)
              == dir.filePath(QStringLiteral("other-dedrm.flac")));
    }

    // 13. Container detection for NCM/QMC.
    const std::array<std::uint8_t, 8> ncmMagic{0x43, 0x54, 0x45, 0x4E,
                                               0x46, 0x44, 0x41, 0x4D};
    const std::vector<std::uint8_t> ncmImage(ncmMagic.begin(), ncmMagic.end());
    CHECK(dedrm::detectContainer(ncmImage, "song.ncm") == dedrm::Container::Ncm);
    CHECK(dedrm::detectContainer(ncmImage, "song.qmc0") == dedrm::Container::Ncm);
    CHECK(dedrm::detectContainer(kgmContainer, "song.ncm") == dedrm::Container::Kgm);
    CHECK(dedrm::detectContainer(std::vector<std::uint8_t>{}, "song.mflac")
          == dedrm::Container::Qmc);
    CHECK(dedrm::detectContainer(std::vector<std::uint8_t>{}, "song.MGG")
          == dedrm::Container::Qmc);
    CHECK(dedrm::detectContainer(std::vector<std::uint8_t>{}, "song.mp3")
          == dedrm::Container::Unknown);
    // 14. Qishui CENC MP4 + PlayAuth synthetic vector.
    const auto qishuiEncrypted = readFixture("qishui/sample-encrypted.mp4");
    const auto qishuiExpected = readFixture("qishui/sample-expected.mp4");
    const auto qishuiPlayAuth = readFixture("qishui/sample.playauth");
    CHECK(!qishuiEncrypted.empty());
    CHECK(!qishuiExpected.empty());
    CHECK(!qishuiPlayAuth.empty());
    CHECK(dedrm::detectContainer(qishuiEncrypted, "sample.bin") == dedrm::Container::Qishui);
    const std::string playAuthText(reinterpret_cast<const char *>(qishuiPlayAuth.data()),
                                   qishuiPlayAuth.size());
    const auto qishuiKey = dedrm::qishui::parseKey(playAuthText);
    CHECK(qishuiKey.ok);
    CHECK(qishuiKey.key[0] == 0x00 && qishuiKey.key[15] == 0xFF);
    const kgm::Result qishuiResult =
        dedrm::qishui::decrypt(qishuiEncrypted, qishuiKey.key);
    CHECK(qishuiResult.status == kgm::Status::Ok);
    CHECK(qishuiResult.format == kgm::Format::M4a);
    CHECK(qishuiResult.audio == qishuiExpected);

    // 15. NCM end-to-end with a synthetic sample.
    const auto ncmSample = readFixture("ncm/sample.ncm");
    const auto ncmExpected = readFixture("ncm/sample.mp3");
    CHECK(!ncmSample.empty());
    CHECK(!ncmExpected.empty());
    const dedrm::NcmDecryptor ncmDecryptor;
    const kgm::Result ncmResult = ncmDecryptor.decrypt(ncmSample);
    CHECK(ncmResult.status == kgm::Status::Ok);
    CHECK(ncmResult.format == kgm::Format::Mp3);
    CHECK(ncmResult.audio == ncmExpected);

    // 16. QMC key derivation/cipher against unlock-music vectors.
    for (const char *base : {"mflac_map", "mflac0_rc4"}) {
        const std::string prefix = std::string("qmc/") + base;
        const auto rawKey = readFixture((prefix + "_key_raw.bin").c_str());
        const auto expectedKey = readFixture((prefix + "_key.bin").c_str());
        const auto cipherData = readFixture((prefix + "_raw.bin").c_str());
        const auto expectedData = readFixture((prefix + "_target.bin").c_str());
        CHECK(!rawKey.empty());
        CHECK(!expectedKey.empty());
        CHECK(!cipherData.empty());
        CHECK(!expectedData.empty());

        bool ok = true;
        try {
            CHECK(dedrm::qmc::deriveKey(rawKey) == expectedKey);
            std::vector<std::uint8_t> data = cipherData;
            dedrm::qmc::decryptData(rawKey, data);
            CHECK(data == expectedData);
        } catch (const std::exception &) {
            ok = false;
        }
        CHECK(ok);
    }

    // 17. QMC QTag container round-trip (map and RC4 keys).
    for (const char *fileName : {"qmc/mflac_map_key_raw.bin", "qmc/mflac0_rc4_key_raw.bin"}) {
        const auto rawKey = readFixture(fileName);
        CHECK(!rawKey.empty());
        std::vector<std::uint8_t> audio = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 0};
        const auto body = pattern(4096, 0x42);
        audio.insert(audio.end(), body.begin(), body.end());

        std::vector<std::uint8_t> encrypted = audio;
        bool ok = true;
        try {
            dedrm::qmc::decryptData(rawKey, encrypted);
        } catch (const std::exception &) {
            ok = false;
        }
        CHECK(ok);

        std::vector<std::uint8_t> container = encrypted;
        container.insert(container.end(), rawKey.begin(), rawKey.end());
        container.push_back(static_cast<std::uint8_t>(','));
        container.push_back('1');
        container.push_back('2');
        container.push_back('3');
        const std::uint32_t keySize =
            static_cast<std::uint32_t>(rawKey.size() + 1 + 3);
        container.push_back(static_cast<std::uint8_t>(keySize >> 24));
        container.push_back(static_cast<std::uint8_t>(keySize >> 16));
        container.push_back(static_cast<std::uint8_t>(keySize >> 8));
        container.push_back(static_cast<std::uint8_t>(keySize));
        container.insert(container.end(), {'Q', 'T', 'a', 'g'});

        const dedrm::QmcDecryptor qmcDecryptor;
        const kgm::Result qmcResult = qmcDecryptor.decrypt(container);
        CHECK(qmcResult.status == kgm::Status::Ok);
        CHECK(qmcResult.format == kgm::Format::Mp3);
        CHECK(qmcResult.audio == audio);
    }

    std::printf("%s (%d failure(s))\n", g_failures == 0 ? "PASSED" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}
