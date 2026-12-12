// 主窗口的曲目列表: 曲库快照的只读模型, 加按来源, 分组与关键字过滤的代理
#pragma once

#include <QAbstractListModel>
#include <QSortFilterProxyModel>

namespace hxdl {

class Library;
class Player;

class TrackModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role { Title = Qt::UserRole + 1, Artist, Group, Local, Cover, LyricCount, LibIndex, Current, SearchText };

    TrackModel(Library *lib, Player *player, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    Library *lib_;
    Player *player_;
    int current_ = -1;
};

class TrackFilter : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY filterChanged)
    Q_PROPERTY(QString group READ group WRITE setGroup NOTIFY filterChanged)
    Q_PROPERTY(int origin READ origin WRITE setOrigin NOTIFY filterChanged) // 0 全部, 1 博客, 2 本地
    Q_PROPERTY(QStringList groups READ groups NOTIFY groupsChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentRow READ currentRow NOTIFY countChanged)
public:
    TrackFilter(TrackModel *src, Library *lib, Player *player, QObject *parent = nullptr);

    QString query() const { return query_; }
    void setQuery(const QString &q);
    QString group() const { return group_; }
    void setGroup(const QString &g);
    int origin() const { return origin_; }
    void setOrigin(int o);
    QStringList groups() const { return groups_; }
    int count() const { return rowCount(); }
    int currentRow() const;

    // 双击: 从这首开始放, 队列是当前可见的列表
    Q_INVOKABLE void play(int row);

signals:
    void filterChanged();
    void groupsChanged();
    void countChanged();

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;

private:
    void rebuildGroups();

    Library *lib_;
    Player *player_;
    QString query_;
    QString group_;
    int origin_ = 0;
    QStringList groups_;
};

} // namespace hxdl
