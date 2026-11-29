// SPDX-License-Identifier: GPL-3.0-or-later
#include "cli.h"

#include "core/container.h"
#include "core/kgmdecryptor.h"
#include "core/ncm/ncmdecryptor.h"
#include "core/qmc/qmcdecryptor.h"
#include "core/qishui/qishui.h"
#include "maskloader.h"
#include "pathutils.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QTextStream>

#include <span>
#include <string>
#include <vector>

namespace {

QString qishuiKeyText(const QString &path, const QString &globalKey)
{
    const QString trimmed = globalKey.trimmed();
    if (!trimmed.isEmpty())
        return trimmed;
    for (const QString &suffix : {QStringLiteral(".key"), QStringLiteral(".playauth")}) {
        QFile keyFile(path + suffix);
        if (!keyFile.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        const QString text = QString::fromUtf8(keyFile.readAll()).trimmed();
        if (!text.isEmpty())
            return text;
    }
    return {};
}

void printUsage(QTextStream &out)
{
    out << "AudioDeDRM " << QCoreApplication::applicationVersion()
        << " - KGM / NCM / QMC / 汽水音乐音频解锁\n\n"
        << "用法:\n"
        << "  audiodedrm                         启动图形界面\n"
        << "  audiodedrm --cli [选项] 文件...     命令行批量解锁\n\n"
        << "选项:\n"
        << "  -o, --out <目录>    输出目录（默认与源文件同目录）\n"
        << "      --overwrite     覆盖已存在的同名输出文件\n"
        << "      --quiet         仅输出每个文件的结果与摘要\n"
        << "      --qishui-key <PlayAuth|32hex>\n"
        << "                      汽水音乐密钥；也可放在音频旁 <文件>.key/.playauth\n"
        << "  -h, --help          显示本帮助\n"
        << "  -V, --version       显示版本与许可证信息\n\n"
        << "示例:\n"
        << "  audiodedrm --cli ~/Music/*.kgm\n"
        << "  audiodedrm --cli --out ~/Music/unlocked --overwrite song.kgm\n"
        << "  audiodedrm --cli --qishui-key 'PlayAuth...' song.bin\n\n"
        << "退出码: 0 全部成功, 1 有文件失败, 2 参数或环境错误\n";
}

void printVersion(QTextStream &out)
{
    out << "AudioDeDRM " << QCoreApplication::applicationVersion() << "\n"
        << "License: GNU GPL v3.0 or later <https://www.gnu.org/licenses/gpl-3.0.html>\n"
        << "KGM/NCM/QMC: unlock-music (MIT), Copyright (c) 2019-2021 MengYX\n"
        << "Qishui CENC: 520Qiuyu/qishui-decrypt-tool (MIT)\n"
        << "Built with Qt " << QLatin1String(qVersion()) << "\n";
}

} // namespace

int runCli(const QStringList &arguments)
{
    QTextStream out(stdout);
    QTextStream err(stderr);

    QStringList files;
    QString outputDir;
    QString qishuiKey;
    bool overwrite = false;
    bool quiet = false;

    // `arguments` does not contain the program name, so start at index 0.
    for (int i = 0; i < arguments.size(); ++i) {
        const QString &argument = arguments.at(i);
        if (argument == QLatin1String("--cli")) {
            continue;
        } else if (argument == QLatin1String("-o") || argument == QLatin1String("--out")) {
            if (i + 1 >= arguments.size()) {
                err << "错误：--out 需要一个目录参数\n";
                return 2;
            }
            outputDir = arguments.at(++i);
        } else if (argument == QLatin1String("--overwrite")) {
            overwrite = true;
        } else if (argument == QLatin1String("--quiet")) {
            quiet = true;
        } else if (argument == QLatin1String("--qishui-key")
                   || argument == QLatin1String("--qishui-playauth")) {
            if (i + 1 >= arguments.size()) {
                err << "错误：--qishui-key 需要一个 PlayAuth 或 32 位 hex 参数\n";
                return 2;
            }
            qishuiKey = arguments.at(++i);
        } else if (argument == QLatin1String("-h") || argument == QLatin1String("--help")) {
            printUsage(out);
            return 0;
        } else if (argument == QLatin1String("-V") || argument == QLatin1String("--version")) {
            printVersion(out);
            return 0;
        } else if (argument.startsWith(QLatin1Char('-'))) {
            err << "错误：未知选项 " << argument << "\n";
            printUsage(err);
            return 2;
        } else {
            files << argument;
        }
    }

    if (files.isEmpty()) {
        printUsage(err);
        return 2;
    }

    std::string error;
    const auto mask = loadEmbeddedMask(&error);
    if (!mask) {
        err << "错误：" << QString::fromStdString(error) << "\n";
        return 2;
    }

    if (!outputDir.isEmpty()) {
        QDir directory(outputDir);
        if (!directory.exists() && !QDir().mkpath(outputDir)) {
            err << "错误：无法创建输出目录 " << outputDir << "\n";
            return 2;
        }
    }

    int successCount = 0;
    int failureCount = 0;

    for (const QString &path : files) {
        const QFileInfo info(path);
        if (!info.isFile()) {
            ++failureCount;
            err << "FAIL " << path << "：文件不存在或不是普通文件\n";
            continue;
        }

        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            ++failureCount;
            err << "FAIL " << path << "：" << file.errorString() << "\n";
            continue;
        }

        const qint64 fileSize = file.size();
        const QByteArray data = file.readAll();
        file.close();

        const auto *raw = reinterpret_cast<const std::uint8_t *>(data.constData());
        const std::span<const std::uint8_t> input(raw, static_cast<std::size_t>(data.size()));
        const dedrm::Container container =
            dedrm::detectContainer(input, info.fileName().toStdString());
        if (container == dedrm::Container::Unknown) {
            ++failureCount;
            err << "FAIL " << path
                << "：不支持的文件格式（支持 KGM / KGMA / VPR / NCM / QMC / 汽水）\n";
            continue;
        }
        if ((container == dedrm::Container::Kgm || container == dedrm::Container::Vpr)
            && static_cast<std::uint64_t>(fileSize) > mask->maxAudioBytes() + 1024 * 1024) {
            ++failureCount;
            err << "FAIL " << path << "：KGM 文件过大，超出 64 MiB 解码上限\n";
            continue;
        }

        kgm::Result result;
        switch (container) {
        case dedrm::Container::Kgm:
        case dedrm::Container::Vpr: {
            const kgm::Decryptor decryptor(mask);
            result = decryptor.decrypt(input);
            break;
        }
        case dedrm::Container::Ncm: {
            const dedrm::NcmDecryptor decryptor;
            result = decryptor.decrypt(input);
            break;
        }
        case dedrm::Container::Qmc: {
            const dedrm::QmcDecryptor decryptor;
            result = decryptor.decrypt(input);
            break;
        }
        case dedrm::Container::Qishui: {
            const QString keyText = qishuiKeyText(path, qishuiKey);
            if (keyText.isEmpty()) {
                result.status = kgm::Status::InvalidHeader;
                result.message = "汽水音乐需要 PlayAuth 或 32 位 hex 密钥（--qishui-key，或文件旁 .key）";
                break;
            }
            const dedrm::qishui::KeyResult key =
                dedrm::qishui::parseKey(keyText.toStdString());
            if (!key.ok) {
                result.status = kgm::Status::InvalidHeader;
                result.message = key.error;
                break;
            }
            result = dedrm::qishui::decrypt(input, key.key);
            break;
        }
        case dedrm::Container::Unknown:
            break;
        }

        if (result.status != kgm::Status::Ok) {
            ++failureCount;
            err << "FAIL " << path << "：" << QString::fromStdString(result.message) << "\n";
            continue;
        }

        const QDir targetDir = outputDir.isEmpty() ? info.absoluteDir() : QDir(outputDir);
        const QString extension = QString::fromLatin1(kgm::formatExtension(result.format));
        const QString baseName = util::decryptedBaseName(info.fileName());
        QString outputPath = util::uniqueFilePath(targetDir, baseName, extension, overwrite);
        // Never overwrite the input file, even when --overwrite is given.
        if (QFileInfo(outputPath).absoluteFilePath() == info.absoluteFilePath()) {
            outputPath = util::uniqueFilePath(targetDir, baseName + QStringLiteral("-2"),
                                              extension, false);
        }

        QSaveFile output(outputPath);
        if (!output.open(QIODevice::WriteOnly)) {
            ++failureCount;
            err << "FAIL " << path << "：无法写入 " << outputPath << "（" << output.errorString()
                << "）\n";
            continue;
        }
        const qint64 written = output.write(reinterpret_cast<const char *>(result.audio.data()),
                                            static_cast<qint64>(result.audio.size()));
        if (written != static_cast<qint64>(result.audio.size()) || !output.commit()) {
            ++failureCount;
            err << "FAIL " << path << "：写入失败（" << output.errorString() << "）\n";
            continue;
        }

        ++successCount;
        if (!quiet)
            out << "OK   " << path << " -> " << outputPath << " [" << kgm::formatName(result.format)
                << "]\n";
    }

    if (!quiet) {
        out << "\n完成：成功 " << successCount << " 个，失败 " << failureCount << " 个\n";
    }

    return failureCount == 0 ? 0 : 1;
}
