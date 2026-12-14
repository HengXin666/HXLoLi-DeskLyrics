// 文件树改名后改 Markdown 里指向它的相对链接, 同 VSCode 的 markdown.updateLinksOnFileMove
#pragma once

#include "write/write_config.h"

#include <QJsonObject>
#include <QStringList>

namespace hxdl::write {

// VSCode 的 markdown.updateLinksOnFileMove.enabled: never | prompt | always, 没设时同 VSCode 为 never
QString linkUpdateMode(const QJsonObject &vscodeSettings);

struct Relink {
    QStringList docs; // 改到的文档, 相对仓库
    int links = 0;
};

// 文件树目录下 .md 与 .mdx 里指向 fromRel (文件或目录) 的相对链接改指 toRel; dryRun 只数不写
Relink relinkMoved(const Profile &p, const QString &fromRel, const QString &toRel, bool dryRun);

} // namespace hxdl::write
