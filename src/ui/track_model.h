// 主窗口的曲目列表: 曲库快照的只读模型, 加按来源, 分组, 关键字过滤与排序的代理
#pragma once

#include <QAbstractListModel>
#include <QSortFilterProxyModel>
#include <QVariantList>

namespace hxdl {

class Library;
class Player;
struct LibraryTrack;

class TrackModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role {
        Title = Qt::UserRole + 1,
        Artist,
        Group,
        Album,
        Folder,
        Local,
        Cover,
        LyricCount,
        LibIndex,
        Current,
        SearchText,
        Duration,
        AddedAt
    };

    TrackModel(Library *lib, Player *player, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    Library *lib_;
    Player *player_;
    int current_ = -1;
};

// 本地歌曲的分组方式与列表排序
enum class GroupBy { Folder = 0, Album = 1, Artist = 2 };
enum class SortBy { Default = 0, Title = 1, Artist = 2, Added = 3, Duration = 4 };

class TrackFilter : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY filterChanged)
    Q_PROPERTY(QString group READ group WRITE setGroup NOTIFY filterChanged)
    Q_PROPERTY(int origin READ origin WRITE setOrigin NOTIFY filterChanged) // 0 全部, 1 博客, 2 本地
    Q_PROPERTY(int groupBy READ groupBy WRITE setGroupBy NOTIFY filterChanged)
    Q_PROPERTY(int sortBy READ sortBy WRITE setSortBy NOTIFY filterChanged)
    // [{name, cover, count}], 侧栏用
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged)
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
    int groupBy() const { return int(groupBy_); }
    void setGroupBy(int g);
    int sortBy() const { return int(sortBy_); }
    void setSortBy(int s);
    QVariantList groups() const { return groups_; }
    int count() const { return rowCount(); }
    int currentRow() const;

    // 双击: 从这首开始放, 队列是当前可见的列表
    Q_INVOKABLE void play(int row);
    // 曲目所在分组的名字 (按当前分组方式)
    QString groupOf(const LibraryTrack &t) const;

signals:
    void filterChanged();
    void groupsChanged();
    void countChanged();

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
    bool lessThan(const QModelIndex &a, const QModelIndex &b) const override;

private:
    void rebuildGroups();
    bool originAccepts(bool local) const;

    Library *lib_;
    Player *player_;
    QString query_;
    QString group_;
    int origin_ = 0;
    GroupBy groupBy_ = GroupBy::Folder;
    SortBy sortBy_ = SortBy::Default;
    QVariantList groups_;
};

} // namespace hxdl
