// 自更新的纯逻辑: 版本号比较, SHA256SUMS 解析, Release 资产名与新文件名
#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <optional>

namespace hxdl::update {

struct SemVer {
    int major = 0;
    int minor = 0;
    int patch = 0;
    QStringList pre; // 1.2.0-rc.1 的 rc, 1; 空表示正式版
};

// 接受 1.2.3, v1.2.3, 1.2.3-rc.1, 1.2.3+build; 其他返回 nullopt
std::optional<SemVer> parseVersion(QString text);
// 按 semver 2.0 的优先级: <0 表示 a 更旧
int compareVersions(const SemVer &a, const SemVer &b);
// 两个都能解析且 latest 更新时为 true
bool isNewer(const QString &latest, const QString &current);

// sha256sum 的输出: "<64 位十六进制>  <文件名>" 或 "<哈希> *<文件名>"; 返回 文件名 -> 小写哈希, 坏行跳过
QHash<QString, QByteArray> parseSha256Sums(const QByteArray &text);

QString appImageAssetName(const QString &version);
// 当前文件名里带旧版本号时换成新版本号, 否则原名不变
QString targetFileName(const QString &currentName, const QString &oldVersion, const QString &newVersion);

} // namespace hxdl::update
