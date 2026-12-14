#include "app/migrate.h"

#include "app/app_names.h"
#include "assets/asset_cache.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <unistd.h>

namespace hxdl {

namespace {

// 写作发布用的 git worktree 登记在博客仓库里, 换路径就失效, 由发布时重建
const QString kSkipInCache = QStringLiteral("write-worktrees");

bool copyTree(const QString &from, const QString &to, bool hardLink) {
    QDir src(from);
    if (!QDir().mkpath(to))
        return false;
    const auto entries = src.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks);
    for (const QFileInfo &e : entries) {
        const QString dst = to + QLatin1Char('/') + e.fileName();
        if (e.isDir()) {
            if (hardLink && e.fileName() == kSkipInCache)
                continue;
            if (!copyTree(e.absoluteFilePath(), dst, hardLink))
                return false;
            continue;
        }
        // 缓存可能有上 G 的音频: 同一文件系统上用硬链接, 不占空间也不慢; 文件都是整体替换写入, 两边互不影响
        if (hardLink &&
            ::link(QFile::encodeName(e.absoluteFilePath()).constData(), QFile::encodeName(dst).constData()) == 0)
            continue;
        if (!QFile::copy(e.absoluteFilePath(), dst))
            return false;
    }
    return true;
}

void migrateDir(QStandardPaths::StandardLocation where, bool hardLink) {
    const QString base = QStandardPaths::writableLocation(where);
    const QString oldDir = base + QLatin1Char('/') + kLegacyAppId;
    const QString newDir = base + QLatin1Char('/') + kAppId;
    if (QFileInfo::exists(newDir) || !QFileInfo(oldDir).isDir())
        return;
    // 先复制到临时目录再改名, 中途退出不会留下半个新目录
    const QString tmp = newDir + QStringLiteral(".migrating-") + QString::number(QCoreApplication::applicationPid());
    if (copyTree(oldDir, tmp, hardLink) && QDir().rename(tmp, newDir)) {
        qInfo("[app] migrated %s -> %s", qPrintable(oldDir), qPrintable(newDir));
        return;
    }
    QDir(tmp).removeRecursively();
    qWarning("[app] cannot migrate %s", qPrintable(oldDir));
}

QString autostartDir() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/autostart/");
}

} // namespace

QString selfExecutable() {
    const QString appimage = qEnvironmentVariable("APPIMAGE");
    return appimage.isEmpty() ? QCoreApplication::applicationFilePath() : appimage;
}

QString autostartPath() {
    return autostartDir() + kAppId + QStringLiteral(".desktop");
}

bool writeAutostartEntry(const QString &path) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=%1\nComment=写作, 播放器与桌面歌词\n"
                           "Exec=\"%2\" --hidden\nIcon=%3\nX-GNOME-Autostart-enabled=true\n")
                .arg(kDisplayName, selfExecutable(), kAppId)
                .toUtf8());
    return f.commit();
}

void migrateLegacyDirs() {
    migrateDir(QStandardPaths::GenericConfigLocation, false);
    migrateDir(QStandardPaths::GenericCacheLocation, true);
    // 曲库文件曾按 CDN tag 分目录, 每次换 tag 整份重下; 收拢成每个路径一份, 旧名下的 files/ 一并收拢
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QLatin1Char('/');
    const QString cache = base + kAppId;
    const qint64 freed =
        collapseTagDirs(cache + QStringLiteral("/files"),
                        {cache + QStringLiteral("/files"), base + kLegacyAppId + QStringLiteral("/files")},
                        cache + QStringLiteral("/playlist"));
    removeTaggedTrackDirs(cache);
    if (freed > 0)
        qInfo("[app] lyric cache collapsed, %lld MB freed", qlonglong(freed >> 20));
}

void migrateLegacyAutostart() {
    const QString oldPath = autostartDir() + kLegacyAppId + QStringLiteral(".desktop");
    if (!QFileInfo::exists(oldPath))
        return;
    const QString newPath = autostartPath();
    if (!QFileInfo::exists(newPath) && !writeAutostartEntry(newPath))
        return;
    QFile::remove(oldPath);
    qInfo("[app] autostart entry moved to %s", qPrintable(newPath));
}

} // namespace hxdl
