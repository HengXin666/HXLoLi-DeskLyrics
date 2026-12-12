#include "output/output_identity.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>

namespace hxdl {

QByteArray readEdid(const QString &connector) {
    if (connector.isEmpty())
        return {};
    // 文件名形如 card2-HDMI-A-3; 多张卡时同名连接器只会有一个处于连接状态
    const QDir drm(QStringLiteral("/sys/class/drm"));
    const auto entries = drm.entryList({QStringLiteral("card*-") + connector}, QDir::Dirs | QDir::System);
    for (const QString &dir : entries) {
        QFile f(drm.filePath(dir) + QStringLiteral("/edid"));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        // sysfs 报告大小为 0, 只能读到 EOF
        const QByteArray data = f.readAll();
        if (data.size() >= 128)
            return data;
    }
    return {};
}

QString edidHashOf(const QByteArray &edid) {
    if (edid.size() < 18)
        return {};
    const QByteArray key = edid.mid(8, 10);
    return QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex().left(16));
}

OutputIdentity identityOf(const QScreen *screen) {
    OutputIdentity id;
    if (!screen)
        return id;
    id.connector = screen->name();
    id.edidHash = edidHashOf(readEdid(id.connector));
    id.make = screen->manufacturer();
    id.model = screen->model();
    const QString prefix = id.connector + QLatin1Char('-');
    if (id.model.startsWith(prefix))
        id.model = id.model.mid(prefix.size());
    id.serial = screen->serialNumber();
    return id;
}

int matchScore(const OutputIdentity &want, const OutputIdentity &have, bool modelUnique) {
    const bool sameConnector = !want.connector.isEmpty() && want.connector == have.connector;
    const bool sameEdid = !want.edidHash.isEmpty() && want.edidHash == have.edidHash;
    if (sameEdid)
        return sameConnector ? 100 : 90;
    if (want.edidHash.isEmpty() || have.edidHash.isEmpty()) {
        // 任一方没有 EDID 时退到型号和连接器
        const bool sameModel = !want.model.isEmpty() && want.make == have.make && want.model == have.model;
        if (sameModel && modelUnique)
            return sameConnector ? 80 : 70;
        if (sameConnector)
            return sameModel ? 75 : 40;
        return 0;
    }
    const bool sameModel = !want.model.isEmpty() && want.make == have.make && want.model == have.model;
    if (sameModel && modelUnique)
        return 70;
    return sameConnector ? 40 : 0;
}

QScreen *findScreen(const OutputIdentity &want, int *scoreOut) {
    const auto screens = QGuiApplication::screens();
    QList<OutputIdentity> ids;
    for (QScreen *s : screens)
        ids.append(identityOf(s));
    QScreen *best = nullptr;
    int bestScore = 0;
    for (qsizetype i = 0; i < screens.size(); ++i) {
        int sameModelCount = 0;
        for (const auto &o : ids)
            sameModelCount += (o.make == ids[i].make && o.model == ids[i].model) ? 1 : 0;
        const int score = matchScore(want, ids[i], sameModelCount == 1);
        if (score > bestScore) {
            bestScore = score;
            best = screens[i];
        }
    }
    if (scoreOut)
        *scoreOut = bestScore;
    return bestScore >= kMatchThreshold ? best : nullptr;
}

QScreen *screenByConnector(const QString &connector) {
    for (QScreen *s : QGuiApplication::screens())
        if (s->name() == connector)
            return s;
    return nullptr;
}

} // namespace hxdl
