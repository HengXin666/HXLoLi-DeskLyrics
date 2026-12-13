// 发布: 在独立 worktree 里 分支 -> 提交 -> 推送 -> 开 PR -> (等检查) 合并 -> 等部署; 不碰主检出, 不推 base 分支
#pragma once

#include "write/write_config.h"

#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <functional>

class QProcess;
class QTimer;

namespace hxdl::write {

class Publisher : public QObject {
    Q_OBJECT
public:
    explicit Publisher(QObject *parent = nullptr);
    ~Publisher() override;

    // dryRun: 建 worktree, 跑检查, 提交, git push --dry-run, 只打印将要开的 PR, 最后删掉 worktree 与分支
    void start(const Profile &p, const QString &docRel, bool dryRun);
    void cancel();
    bool busy() const { return busy_; }
    QJsonObject state() const;

signals:
    void changed(const QJsonObject &state);

private:
    struct Stage {
        QString label;
        std::function<void()> run;
        QString status = QStringLiteral("todo"); // todo | run | ok | skip | fail
    };
    using Done = std::function<void(int code, const QString &out)>;

    void buildStages();
    void next();
    void finish(const QString &error);
    void cleanup();
    void log(const QString &line);
    void emitState();
    // 跑一条命令, 输出进日志; 成功 (code 0) 才调 done, 除非 allowFail
    void run(const QString &cwd, const QString &program, const QStringList &args, Done done, bool allowFail = false);
    void skip();
    void pollChecks(int round);
    void pollDeploy(const QString &sha, int round);
    void later(int ms, std::function<void()> fn);
    QStringList referencedFiles() const;
    QString tokens(QString text) const;

    Profile p_;
    QString doc_;
    QString docText_;
    bool dryRun_ = false;
    bool busy_ = false;
    QList<Stage> stages_;
    int at_ = -1;
    QString wt_;
    QString branch_;
    QString action_;
    QString title_;
    QString kind_;
    QString route_;
    QString prUrl_;
    QString liveUrl_;
    QString error_;
    QString phase_ = QStringLiteral("idle"); // idle | running | done | failed
    QStringList files_;
    QStringList log_;
    QProcess *proc_ = nullptr;
    QTimer *timer_ = nullptr;
};

} // namespace hxdl::write
