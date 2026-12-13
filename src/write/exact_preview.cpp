#include "write/exact_preview.h"

#include "write/posts.h"
#include "write/proc.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QTimer>

namespace hxdl::write {

namespace {
constexpr int kProbeEveryMs = 1500;
constexpr int kProbeTries = 240; // 6 分钟, 首次编译大站点要很久
constexpr int kLogMax = 6000;
} // namespace

ExactPreview::ExactPreview(QObject *parent)
    : QObject(parent), net_(new QNetworkAccessManager(this)), timer_(new QTimer(this)) {
    timer_->setSingleShot(true);
    connect(timer_, &QTimer::timeout, this, &ExactPreview::probe);
}

ExactPreview::~ExactPreview() {
    stop();
}

QString ExactPreview::urlFor(const Profile &p, const QString &route) const {
    return expand(p.exact.url,
                  {{QStringLiteral("port"), QString::number(p.exact.port)}, {QStringLiteral("route"), route}});
}

QJsonObject ExactPreview::state() const {
    return QJsonObject{{QStringLiteral("phase"), phase_},
                       {QStringLiteral("url"), url_},
                       {QStringLiteral("owned"), owned_},
                       {QStringLiteral("log"), log_}};
}

void ExactPreview::setPhase(const QString &phase) {
    phase_ = phase;
    emit changed(state());
}

void ExactPreview::start(const Profile &p, const QString &route) {
    url_ = urlFor(p, route);
    if (phase_ == QLatin1String("ready") || phase_ == QLatin1String("starting")) {
        emit changed(state());
        return;
    }
    log_.clear();
    tries_ = 0;
    owned_ = false;
    // 先看地址是否已经能访问 (用户自己开着 dev server)
    QNetworkReply *r = net_->head(QNetworkRequest(QUrl(url_)));
    connect(r, &QNetworkReply::finished, this, [this, r, p] {
        r->deleteLater();
        if (r->error() == QNetworkReply::NoError || r->error() > QNetworkReply::UnknownNetworkError) {
            setPhase(QStringLiteral("ready"));
            return;
        }
        if (p.exact.command.trimmed().isEmpty()) {
            log_ = QStringLiteral("没有配置精确预览命令, 且 ") + url_ + QStringLiteral(" 无法访问");
            setPhase(QStringLiteral("failed"));
            return;
        }
        const QString cmd = expand(p.exact.command, {{QStringLiteral("port"), QString::number(p.exact.port)}});
        proc_ = new QProcess(this);
        proc_->setWorkingDirectory(p.repo);
        proc_->setProcessChannelMode(QProcess::MergedChannels);
        connect(proc_, &QProcess::readyRead, this, [this] {
            log_ += QString::fromUtf8(proc_->readAll());
            if (log_.size() > kLogMax)
                log_ = log_.right(kLogMax);
        });
        connect(proc_, &QProcess::finished, this, [this](int code) {
            proc_->deleteLater();
            proc_ = nullptr;
            owned_ = false;
            timer_->stop();
            log_ += QStringLiteral("\n命令已退出 (退出码 %1)").arg(code);
            setPhase(QStringLiteral("failed"));
        });
        owned_ = true;
        log_ = QStringLiteral("$ ") + cmd + u'\n';
        startInGroup(proc_, QStringLiteral("bash"), {QStringLiteral("-lc"), cmd});
        setPhase(QStringLiteral("starting"));
        timer_->start(kProbeEveryMs);
    });
}

void ExactPreview::probe() {
    if (phase_ != QLatin1String("starting"))
        return;
    QNetworkReply *r = net_->head(QNetworkRequest(QUrl(url_)));
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (phase_ != QLatin1String("starting"))
            return;
        if (r->error() == QNetworkReply::NoError || r->error() > QNetworkReply::UnknownNetworkError) {
            setPhase(QStringLiteral("ready"));
            return;
        }
        if (++tries_ >= kProbeTries) {
            log_ += QStringLiteral("\n等待 ") + url_ + QStringLiteral(" 超时");
            stop();
            setPhase(QStringLiteral("failed"));
            return;
        }
        emit changed(state());
        timer_->start(kProbeEveryMs);
    });
}

void ExactPreview::stop() {
    timer_->stop();
    if (QProcess *p = std::exchange(proc_, nullptr)) {
        p->disconnect(this);
        stopGroup(p);
        p->deleteLater();
    }
    owned_ = false;
    if (phase_ != QLatin1String("stopped"))
        setPhase(QStringLiteral("stopped"));
}

} // namespace hxdl::write
