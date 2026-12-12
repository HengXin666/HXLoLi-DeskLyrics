#include "app/config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace hxdl {

QString configPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           QStringLiteral("/hx-desk-lyrics/config.json");
}

OverlayConfig loadConfig() {
    OverlayConfig cfg;
    QFile f(configPath());
    if (!f.open(QIODevice::ReadOnly))
        return cfg;
    QJsonParseError err{};
    const QJsonObject root = QJsonDocument::fromJson(f.readAll(), &err).object();
    if (err.error != QJsonParseError::NoError) {
        qWarning("[config] %s: %s, using defaults", qPrintable(configPath()), qPrintable(err.errorString()));
        return cfg;
    }
    cfg.version = root.value(QStringLiteral("version")).toInt(1);
    cfg.overlayLayer = root.value(QStringLiteral("layer")).toString() == QLatin1String("overlay");
    cfg.locked = root.value(QStringLiteral("locked")).toBool(true);
    cfg.keepAspect = root.value(QStringLiteral("keepAspect")).toBool(false);
    cfg.port = quint16(root.value(QStringLiteral("port")).toInt(cfg.port));
    cfg.shown = root.value(QStringLiteral("shown")).toBool(true);
    cfg.maxFps = std::clamp(root.value(QStringLiteral("maxFps")).toInt(cfg.maxFps), 1, 120);
    const QJsonObject pin = root.value(QStringLiteral("pinned")).toObject();
    if (!pin.isEmpty()) {
        PinnedPlacement p;
        p.output.connector = pin.value(QStringLiteral("connector")).toString();
        p.output.edidHash = pin.value(QStringLiteral("edidHash")).toString();
        p.output.make = pin.value(QStringLiteral("make")).toString();
        p.output.model = pin.value(QStringLiteral("model")).toString();
        p.output.serial = pin.value(QStringLiteral("serial")).toString();
        p.anchor = parseAnchor(pin.value(QStringLiteral("anchor")).toString()).value_or(Anchor9::Bottom);
        p.marginX = pin.value(QStringLiteral("marginX")).toInt(p.marginX);
        p.marginY = pin.value(QStringLiteral("marginY")).toInt(p.marginY);
        p.width = pin.value(QStringLiteral("width")).toInt(p.width);
        p.height = pin.value(QStringLiteral("height")).toInt(p.height);
        cfg.pinned = p;
    }
    return cfg;
}

bool saveConfig(const OverlayConfig &cfg) {
    QJsonObject root{
        {QStringLiteral("version"), cfg.version},
        {QStringLiteral("layer"), cfg.overlayLayer ? QStringLiteral("overlay") : QStringLiteral("top")},
        {QStringLiteral("locked"), cfg.locked},
        {QStringLiteral("keepAspect"), cfg.keepAspect},
        {QStringLiteral("port"), cfg.port},
        {QStringLiteral("maxFps"), cfg.maxFps},
        {QStringLiteral("shown"), cfg.shown},
    };
    if (cfg.pinned) {
        const auto &p = *cfg.pinned;
        root.insert(QStringLiteral("pinned"), QJsonObject{
                                                  {QStringLiteral("edidHash"), p.output.edidHash},
                                                  {QStringLiteral("connector"), p.output.connector},
                                                  {QStringLiteral("make"), p.output.make},
                                                  {QStringLiteral("model"), p.output.model},
                                                  {QStringLiteral("serial"), p.output.serial},
                                                  {QStringLiteral("anchor"), anchorName(p.anchor)},
                                                  {QStringLiteral("marginX"), p.marginX},
                                                  {QStringLiteral("marginY"), p.marginY},
                                                  {QStringLiteral("width"), p.width},
                                                  {QStringLiteral("height"), p.height},
                                              });
    }
    const QString path = configPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

} // namespace hxdl
