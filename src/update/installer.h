// 把下载好并校验过的 AppImage 换到原位: 新文件原子改名过去, 旧文件留一份在同目录的 .old/
#pragma once

#include <QString>
#include <QStringList>

namespace hxdl::update {

struct InstallResult {
    QString newPath;    // 之后启动用的路径
    QString backupPath; // 旧文件的备份
    QString error;      // 非空表示失败, 原文件保持不动
};

// part 必须与 current 在同一目录 (rename 才是原子的); 文件名带旧版本号时新文件用新版本号命名, 旧文件移进 .old/
InstallResult installAppImage(const QString &part, const QString &current, const QString &oldVersion,
                              const QString &newVersion);

// 把 .desktop 里指向 oldExe 的路径换成 newExe; 返回改了几个文件
int repointDesktopFiles(const QStringList &files, const QString &oldExe, const QString &newExe);

} // namespace hxdl::update
