// 精确预览: 在博客目录跑配置的命令 (默认 dev server), 等它的地址能访问; 地址已经能访问就直接用, 不另起
#pragma once

#include "write/write_config.h"

#include <QJsonObject>
#include <QObject>

class QNetworkAccessManager;
class QProcess;
class QTimer;

namespace hxdl::write {

class ExactPreview : public QObject {
    Q_OBJECT
public:
    explicit ExactPreview(QObject *parent = nullptr);
    ~ExactPreview() override;

    void start(const Profile &p, const QString &route);
    // 只停自己起的进程
    void stop();
    QString urlFor(const Profile &p, const QString &route) const;
    QJsonObject state() const;

signals:
    void changed(const QJsonObject &state);

private:
    void probe();
    void setPhase(const QString &phase);

    QNetworkAccessManager *net_;
    QProcess *proc_ = nullptr;
    QTimer *timer_;
    QString url_;
    QString phase_ = QStringLiteral("stopped"); // stopped | starting | ready | failed
    QString log_;
    int tries_ = 0;
    bool owned_ = false;
};

} // namespace hxdl::write
