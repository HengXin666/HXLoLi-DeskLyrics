// 盯着博客仓库的 Git 状态: 换仓库时找顶层, 保存, 文件树操作, 回到窗口与 .git 或文件树目录里增删改名时重跑 git status;
// 只在有事件时跑, 空闲时不轮询
#pragma once

#include "write/git_status.h"

#include <QFileSystemWatcher>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QTimer>

class QProcess;

namespace hxdl::write {

class GitRepo : public QObject {
    Q_OBJECT
public:
    explicit GitRepo(QObject *parent = nullptr);

    // 博客仓库目录与文件树的顶层目录 (绝对路径); 不是 Git 仓库时状态一直为空
    void setRoot(const QString &dir, const QStringList &treeDirs);
    // 有了变动: 稍等一下再跑, 连续的事件只跑一次
    void refresh();
    // {files, dirs, under, head}; 不是仓库时为空对象
    QJsonObject state() const { return state_; }
    // HEAD 里这个文件的内容 (rel 相对博客仓库); 没有提交过或不在仓库里时 ok 为假
    struct Base {
        bool ok = false;
        QByteArray text;
    };
    Base headText(const QString &rel) const;

signals:
    void changed();

private:
    void locate();
    // 连同子目录一起盯; 新建的子目录在它的父目录变动时补上
    void watchTree(const QString &dir);
    void onDirChanged(const QString &dir);
    void run();
    void publish(const QJsonObject &s);

    QString root_;
    QStringList treeDirs_;
    QSet<QString> watched_;
    QString top_;    // Git 顶层
    QString prefix_; // 博客仓库在顶层里的相对目录, 以 / 结尾或为空
    QString gitDir_;
    QJsonObject state_;
    QFileSystemWatcher watch_;
    QTimer debounce_;
    QProcess *proc_ = nullptr;
    bool again_ = false;
};

} // namespace hxdl::write
