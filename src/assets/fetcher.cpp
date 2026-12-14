#include "assets/fetcher.h"

#include "app/app_names.h"

#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>
#include <zlib.h>

namespace hxdl {

namespace {

constexpr int kTransferTimeoutMs = 15000;

QUrl withPath(const QString &base, const QString &rel, const QString &query) {
    QUrl u(base);
    u.setPath(u.path() + rel, QUrl::DecodedMode);
    if (!query.isEmpty())
        u.setQuery(query.startsWith(QLatin1Char('?')) ? query.mid(1) : query);
    return u;
}

} // namespace

Fetcher::Fetcher(QNetworkAccessManager *nam, proto::Cdn cdn, QStringList localRoots, QObject *parent)
    : QObject(parent), nam_(nam), cdn_(std::move(cdn)), localRoots_(std::move(localRoots)) {}

void Fetcher::request(const QUrl &url, const QString &source, const QString &etag,
                      std::function<void(FetchResult)> done) {
    QNetworkRequest req(url);
    req.setTransferTimeout(kTransferTimeoutMs);
    req.setHeader(QNetworkRequest::UserAgentHeader, kAppId);
    if (!etag.isEmpty())
        req.setRawHeader("If-None-Match", etag.toUtf8());
    QNetworkReply *reply = nam_->get(req);
    connect(reply, &QNetworkReply::finished, this, [reply, source, done = std::move(done)] {
        reply->deleteLater();
        FetchResult r;
        r.source = source;
        r.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        r.etag = QString::fromUtf8(reply->rawHeader("ETag"));
        if (reply->error() != QNetworkReply::NoError && r.status == 0)
            r.error = reply->errorString();
        else
            r.body = reply->readAll();
        done(std::move(r));
    });
}

bool Fetcher::readLocal(const QString &rel, FetchResult *out) const {
    for (const QString &root : localRoots_) {
        QFile f(root + rel);
        if (f.open(QIODevice::ReadOnly)) {
            out->status = 200;
            out->body = f.readAll();
            out->source = QStringLiteral("local");
            out->error.clear();
            return true;
        }
    }
    return false;
}

void Fetcher::get(const QString &rel, bool fallbackLocal, Done done, const QString &etag) {
    request(withPath(cdn_.origin, rel, cdn_.query), QStringLiteral("cf"), etag,
            [this, rel, fallbackLocal, etag, done](FetchResult cf) {
                if (cf.status > 0 && cf.status < 500 && (cf.ok() || cf.notModified() || !fallbackLocal)) {
                    done(cf);
                    return;
                }
                auto local = [this, rel, done](FetchResult last) {
                    FetchResult r;
                    if (readLocal(rel, &r)) {
                        done(r);
                        return;
                    }
                    done(last);
                };
                // 404 不换节点 (jsDelivr 只托管一部分), 直接查本地
                if (cf.status == 404 || cdn_.jsdelivr.isEmpty()) {
                    local(cf);
                    return;
                }
                qInfo("[fetch] CF %s for %s, trying jsDelivr",
                      cf.status ? qPrintable(QString::number(cf.status)) : qPrintable(cf.error), qPrintable(rel));
                request(withPath(cdn_.jsdelivr, rel, QString()), QStringLiteral("jsdelivr"), etag,
                        [local, done](FetchResult js) {
                            if (js.ok() || js.notModified())
                                done(js);
                            else
                                local(js);
                        });
            });
}

void Fetcher::getUrl(const QString &url, Done done) {
    request(QUrl(url), QStringLiteral("url"), QString(), [done](FetchResult r) { done(r); });
}

QByteArray gunzip(const QByteArray &gz, QString *err) {
    z_stream zs{};
    if (inflateInit2(&zs, 16 + MAX_WBITS) != Z_OK) {
        *err = QStringLiteral("inflateInit2 failed");
        return {};
    }
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(gz.constData()));
    zs.avail_in = uInt(gz.size());
    QByteArray out;
    char buf[1 << 16];
    int rc = Z_OK;
    while (rc == Z_OK) {
        zs.next_out = reinterpret_cast<Bytef *>(buf);
        zs.avail_out = sizeof(buf);
        rc = inflate(&zs, Z_NO_FLUSH);
        out.append(buf, qsizetype(sizeof(buf) - zs.avail_out));
    }
    inflateEnd(&zs);
    if (rc != Z_STREAM_END) {
        *err = QStringLiteral("gunzip failed (%1)").arg(rc);
        return {};
    }
    return out;
}

} // namespace hxdl
