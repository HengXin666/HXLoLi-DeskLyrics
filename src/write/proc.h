// 子进程: 去掉 AppImage 注入的库与插件路径, 让 git, gh, npm, code 用系统自己的
#pragma once

#include <QProcessEnvironment>
#include <QStringList>

class QProcess;

namespace hxdl::write {

QProcessEnvironment cleanEnv();
// 新进程组: 停的时候连同它拉起的子进程 (npm -> node) 一起停
void startInGroup(QProcess *p, const QString &program, const QStringList &args);
void stopGroup(QProcess *p);

} // namespace hxdl::write
