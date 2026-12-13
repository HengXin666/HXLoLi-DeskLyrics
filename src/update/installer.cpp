#include "update/installer.h"

#include "update/version.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <cstdio>
#include <unistd.h>

namespace hxdl::update {

namespace {

const QString kBackupDir = QStringLiteral(".old");
const QString kAssetPrefix = QStringLiteral("HXLoLi_Studio-");

bool renameOver(const QString &from, const QString &to) {
    return std::rename(QFile::encodeName(from).constData(), QFile::encodeName(to).constData()) == 0;
}

// 备份只留最新一份; 别的程序 (如改名前的 HXLoLi_Music) 放在 .old 里的不碰
void pruneBackups(const QDir &dir, const QString &keep) {
    for (const QFileInfo &f : dir.entryInfoList({kAssetPrefix + QStringLiteral("*.AppImage")}, QDir::Files))
        if (f.fileName() != keep)
            QFile::remove(f.absoluteFilePath());
}

} // namespace

InstallResult installAppImage(const QString &part, const QString &current, const QString &oldVersion,
                              const QString &newVersion) {
    InstallResult r;
    const QFileInfo cur(current);
    QDir dir = cur.absoluteDir();
    if (!QFile::setPermissions(part, QFile::permissions(part) | QFileDevice::ExeOwner | QFileDevice::ExeGroup |
                                         QFileDevice::ExeOther | QFileDevice::ReadGroup | QFileDevice::ReadOther)) {
        r.error = QStringLiteral("无法设为可执行: ") + part;
        return r;
    }
    if (!dir.mkpath(kBackupDir)) {
        r.error = QStringLiteral("无法创建备份目录: ") + dir.filePath(kBackupDir);
        return r;
    }
    const QDir backups(dir.filePath(kBackupDir));
    r.backupPath = backups.filePath(cur.fileName());
    r.newPath = dir.filePath(targetFileName(cur.fileName(), oldVersion, newVersion));
    QFile::remove(r.backupPath);

    if (r.newPath == cur.absoluteFilePath()) {
        // 同名: 先给旧文件做硬链接备份, 再把新文件原子地盖上去, 路径任何时刻都有一个完整文件
        const QByteArray from = QFile::encodeName(current), to = QFile::encodeName(r.backupPath);
        if (::link(from.constData(), to.constData()) != 0 && !QFile::copy(current, r.backupPath)) {
            r.error = QStringLiteral("无法备份旧文件到 ") + r.backupPath;
            return r;
        }
        if (!renameOver(part, r.newPath)) {
            r.error = QStringLiteral("无法替换 ") + r.newPath;
            return r;
        }
    } else {
        if (!renameOver(part, r.newPath)) {
            r.error = QStringLiteral("无法写入 ") + r.newPath;
            return r;
        }
        if (!renameOver(current, r.backupPath))
            qWarning("[update] old file kept in place: %s", qPrintable(current));
    }
    pruneBackups(backups, cur.fileName());
    return r;
}

int repointDesktopFiles(const QStringList &files, const QString &oldExe, const QString &newExe) {
    int changed = 0;
    if (oldExe == newExe)
        return 0;
    for (const QString &path : files) {
        QFile in(path);
        if (!in.open(QIODevice::ReadOnly))
            continue;
        QString text = QString::fromUtf8(in.readAll());
        in.close();
        if (!text.contains(oldExe))
            continue;
        text.replace(oldExe, newExe);
        QSaveFile out(path);
        if (out.open(QIODevice::WriteOnly) && out.write(text.toUtf8()) >= 0 && out.commit())
            ++changed;
    }
    return changed;
}

} // namespace hxdl::update
