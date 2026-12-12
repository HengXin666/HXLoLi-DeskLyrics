#include "bridge/protocol.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace hxdl::proto {

namespace {

QString str(const QJsonObject &o, const char *key) {
    return o.value(QLatin1String(key)).toString();
}
double num(const QJsonObject &o, const char *key, double def = 0) {
    return o.value(QLatin1String(key)).toDouble(def);
}

State parseState(const QJsonObject &o, bool seek) {
    State s;
    s.playing = o.value(QLatin1String("playing")).toBool();
    s.positionMs = num(o, "positionMs");
    s.rate = num(o, "rate", 1);
    if (s.rate <= 0)
        s.rate = 1;
    s.sentAtEpochMs = num(o, "sentAtEpochMs");
    s.offsetMs = num(o, "offsetMs");
    s.seek = seek || o.value(QLatin1String("seek")).toBool();
    return s;
}

} // namespace

std::optional<Message> parse(const QByteArray &json, QString *err) {
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        *err = QStringLiteral("bad json: ") + pe.errorString();
        return std::nullopt;
    }
    const QJsonObject o = doc.object();
    const QString type = str(o, "type");
    if (type == QLatin1String("hello")) {
        Hello h{o.value(QLatin1String("proto")).toInt(), str(o, "client"), str(o, "tabId")};
        if (h.proto != kVersion) {
            *err = QStringLiteral("unsupported proto %1").arg(h.proto);
            return std::nullopt;
        }
        return h;
    }
    if (type == QLatin1String("track")) {
        Track t;
        t.trackId = str(o, "trackId");
        t.lyricKey = str(o, "lyricKey");
        t.detailId = str(o, "detailId");
        t.title = str(o, "title");
        t.artist = str(o, "artist");
        t.assPath = str(o, "assPath");
        t.cdnTag = str(o, "cdnTag");
        const QJsonObject cdn = o.value(QLatin1String("cdn")).toObject();
        t.cdn = {str(cdn, "origin"), str(cdn, "query"), str(cdn, "jsdelivr")};
        for (const QJsonValue &v : o.value(QLatin1String("fonts")).toArray())
            t.fonts << v.toString();
        t.fallbackFontUrl = str(o, "fallbackFontUrl");
        t.offsetMs = num(o, "offsetMs");
        if (t.trackId.isEmpty() || !t.assPath.startsWith(QLatin1String("/static/")) || t.cdn.origin.isEmpty()) {
            *err = QStringLiteral("track needs trackId, assPath (/static/...) and cdn.origin");
            return std::nullopt;
        }
        if (t.detailId.isEmpty())
            t.detailId = t.trackId;
        if (t.lyricKey.isEmpty())
            t.lyricKey = QStringLiteral("default");
        return t;
    }
    if (type == QLatin1String("state"))
        return parseState(o, false);
    if (type == QLatin1String("seek"))
        return parseState(o, true);
    if (type == QLatin1String("stop"))
        return Stop{str(o, "reason")};
    *err = QStringLiteral("unknown type ") + type;
    return std::nullopt;
}

QByteArray status(const QString &state, const QString &trackId, const QString &detail) {
    QJsonObject o{{QStringLiteral("type"), QStringLiteral("status")},
                  {QStringLiteral("proto"), kVersion},
                  {QStringLiteral("state"), state},
                  {QStringLiteral("trackId"), trackId}};
    if (!detail.isEmpty())
        o.insert(QStringLiteral("detail"), detail);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

} // namespace hxdl::proto
