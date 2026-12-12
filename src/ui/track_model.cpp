#include "ui/track_model.h"

#include "library/library.h"
#include "player/player.h"

#include <algorithm>

namespace hxdl {

TrackModel::TrackModel(Library *lib, Player *player, QObject *parent)
    : QAbstractListModel(parent), lib_(lib), player_(player) {
    connect(lib_, &Library::changed, this, [this] {
        beginResetModel();
        current_ = player_->current();
        endResetModel();
    });
    connect(player_, &Player::trackChanged, this, [this] {
        const int old = current_;
        current_ = player_->current();
        for (int r : {old, current_})
            if (r >= 0 && r < rowCount())
                emit dataChanged(index(r), index(r), {Current});
    });
}

int TrackModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : int(lib_->tracks().size());
}

QVariant TrackModel::data(const QModelIndex &index, int role) const {
    const auto &all = lib_->tracks();
    if (!index.isValid() || index.row() >= all.size())
        return {};
    const LibraryTrack &t = all[index.row()];
    switch (role) {
    case Title: return t.title;
    case Artist: return t.artist;
    case Group: return t.group;
    case Local: return t.origin == Origin::Local;
    case Cover: return lib_->coverUrl(t);
    case LyricCount: return int(t.lyrics.size());
    case LibIndex: return index.row();
    case Current: return index.row() == current_;
    case SearchText: return QString(t.title + QLatin1Char(' ') + t.artist + QLatin1Char(' ') + t.group).toLower();
    default: return {};
    }
}

QHash<int, QByteArray> TrackModel::roleNames() const {
    return {{Title, "title"},       {Artist, "artist"},     {Group, "group"},
            {Local, "local"},       {Cover, "cover"},       {LyricCount, "lyricCount"},
            {LibIndex, "libIndex"}, {Current, "isCurrent"}, {SearchText, "searchText"}};
}

TrackFilter::TrackFilter(TrackModel *src, Library *lib, Player *player, QObject *parent)
    : QSortFilterProxyModel(parent), lib_(lib), player_(player) {
    setSourceModel(src);
    connect(this, &QAbstractItemModel::modelReset, this, &TrackFilter::countChanged);
    connect(this, &QAbstractItemModel::rowsInserted, this, &TrackFilter::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &TrackFilter::countChanged);
    connect(player_, &Player::trackChanged, this, &TrackFilter::countChanged);
    connect(lib_, &Library::changed, this, &TrackFilter::rebuildGroups);
    rebuildGroups();
}

void TrackFilter::setQuery(const QString &q) {
    if (q == query_)
        return;
    beginFilterChange();
    query_ = q;
    endFilterChange(Direction::Rows);
    emit filterChanged();
}

void TrackFilter::setGroup(const QString &g) {
    if (g == group_)
        return;
    beginFilterChange();
    group_ = g;
    endFilterChange(Direction::Rows);
    emit filterChanged();
}

void TrackFilter::setOrigin(int o) {
    if (o == origin_)
        return;
    beginFilterChange();
    origin_ = o;
    group_.clear();
    endFilterChange(Direction::Rows);
    rebuildGroups();
    emit filterChanged();
}

int TrackFilter::currentRow() const {
    const int lib = player_->current();
    if (lib < 0)
        return -1;
    return mapFromSource(sourceModel()->index(lib, 0)).row();
}

void TrackFilter::play(int row) {
    QList<int> queue;
    for (int r = 0; r < rowCount(); ++r)
        queue << mapToSource(index(r, 0)).row();
    if (row >= 0 && row < queue.size())
        player_->playIndex(queue[row], queue);
}

bool TrackFilter::filterAcceptsRow(int row, const QModelIndex &parent) const {
    const QModelIndex i = sourceModel()->index(row, 0, parent);
    const bool local = i.data(TrackModel::Local).toBool();
    if ((origin_ == 1 && local) || (origin_ == 2 && !local))
        return false;
    if (!group_.isEmpty() && i.data(TrackModel::Group).toString() != group_)
        return false;
    if (query_.isEmpty())
        return true;
    const QString hay = i.data(TrackModel::SearchText).toString();
    const auto words = query_.toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return std::all_of(words.begin(), words.end(), [&](const QString &w) { return hay.contains(w); });
}

void TrackFilter::rebuildGroups() {
    QStringList g;
    for (const LibraryTrack &t : lib_->tracks()) {
        const bool local = t.origin == Origin::Local;
        if ((origin_ == 1 && local) || (origin_ == 2 && !local))
            continue;
        if (!g.contains(t.group))
            g << t.group;
    }
    if (g != groups_) {
        groups_ = g;
        emit groupsChanged();
    }
}

} // namespace hxdl
