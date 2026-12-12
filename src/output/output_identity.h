// 显示器身份: 连接器名 + EDID 摘要, 以及按身份在当前屏幕里找回原显示器
#pragma once

#include <QList>
#include <QString>

class QScreen;

namespace hxdl {

struct OutputIdentity {
    QString connector; // QScreen::name(), 如 HDMI-A-3
    QString edidHash;  // EDID base block 8..17 字节 (厂商, 产品码, 序列, 生产周/年) 的 sha256 前 16 位
    QString make;
    QString model; // 去掉 KWin 加在前面的 "<connector>-"
    QString serial;
};

// 读 /sys/class/drm/card*-<connector>/edid, 读不到返回空
QByteArray readEdid(const QString &connector);
QString edidHashOf(const QByteArray &edid);
OutputIdentity identityOf(const QScreen *screen);

// 分数: edid+connector 100, 仅 edid 90, make+model 且唯一 70, 仅 connector 40
int matchScore(const OutputIdentity &want, const OutputIdentity &have, bool modelUnique);
inline constexpr int kMatchThreshold = 60;

// 返回最高分且不低于阈值的屏幕, 没有返回 nullptr
QScreen *findScreen(const OutputIdentity &want, int *scoreOut = nullptr);
QScreen *screenByConnector(const QString &connector);

} // namespace hxdl
