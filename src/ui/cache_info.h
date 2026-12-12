// 本地缓存一览: 统计 ~/.cache/hx-desk-lyrics 下各类文件的大小, 可按类清理
// 只在设置页打开时统计一次 (后台线程遍历目录), 不常驻, 没有定时器
#pragma once

#include <QObject>
#include <QVariantList>

namespace hxdl {

class CacheInfo : public QObject {
    Q_OBJECT
    // 每项 {key, name, hint, bytes, files}
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(qint64 total READ total NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString root READ root CONSTANT)
public:
    explicit CacheInfo(QString root, QObject *parent = nullptr);

    QVariantList entries() const { return entries_; }
    qint64 total() const { return total_; }
    bool busy() const { return busy_; }
    QString root() const { return root_; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void clear(const QString &key);
    Q_INVOKABLE QString human(qint64 bytes) const;

signals:
    void changed();
    // 清掉了歌词资源: 当前曲目需要重新加载
    void lyricsCleared();

private:
    void run(const QString &clearKey);

    QString root_;
    QVariantList entries_;
    qint64 total_ = 0;
    bool busy_ = false;
};

} // namespace hxdl
