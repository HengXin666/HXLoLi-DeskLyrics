// 取音乐库文件: CF (带 tag) -> 网络错误或 5xx 时 jsDelivr -> 都不行时本地 HXLoLi-Music 仓库
#pragma once

#include "bridge/protocol.h"

#include <QObject>
#include <functional>

class QNetworkAccessManager;

namespace hxdl {

struct FetchResult {
    int status = 0; // HTTP 状态; 本地文件为 200; 网络都不通为 0
    QByteArray body;
    QString error;
    QString source; // "cf" | "jsdelivr" | "local" | "url"
    QString etag;
    bool ok() const { return status == 200; }
    bool notModified() const { return status == 304; }
    // 网络不通或服务端出错, 值得过一会再试
    bool transient() const { return status == 0 || status >= 500; }
};

class Fetcher : public QObject {
    Q_OBJECT
public:
    using Done = std::function<void(const FetchResult &)>;

    Fetcher(QNetworkAccessManager *nam, proto::Cdn cdn, QStringList localRoots, QObject *parent = nullptr);

    // rel 为 "/static/..." 解码后的路径; fallbackLocal: CF 回 404 时也查本地仓库;
    // etag 非空时带 If-None-Match, 远端没变回 304
    void get(const QString &rel, bool fallbackLocal, Done done, const QString &etag = QString());
    // 任意绝对地址 (博客站点上的兜底字体)
    void getUrl(const QString &url, Done done);

private:
    void request(const QUrl &url, const QString &source, const QString &etag, std::function<void(FetchResult)> done);
    bool readLocal(const QString &rel, FetchResult *out) const;

    QNetworkAccessManager *nam_;
    proto::Cdn cdn_;
    QStringList localRoots_;
};

// 1f8b 开头的 gzip 解压
QByteArray gunzip(const QByteArray &gz, QString *err);

} // namespace hxdl
