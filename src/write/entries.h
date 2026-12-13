// 文件树的右键操作落盘: 新建文件或文件夹, 重命名, 移到回收站; 路径都相对仓库, 不许越出仓库
#pragma once

#include "write/write_config.h"

#include <QString>

namespace hxdl::write {

struct EntryResult {
    QString rel;   // 新路径, 相对仓库
    QString error; // 非空表示没做
};

// 在 parentRel 目录里新建; 没有扩展名的文件补 .md
EntryResult createEntry(const Profile &p, const QString &parentRel, const QString &name, bool dir);
// 同目录内改名
EntryResult renameEntry(const Profile &p, const QString &rel, const QString &name);
// 移到回收站; 系统没有回收站时报错, 不直接删
EntryResult removeEntry(const Profile &p, const QString &rel);

} // namespace hxdl::write
