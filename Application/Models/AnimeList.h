#pragma once

#include "Models/LibraryModels.h"

#include <QUrl>

namespace tempest {

/// A series of the library that is known to be an anime.
struct AnimeItem {
    QString id; ///< Of the series.
    QString title;
    QUrl cover;
    int seasonCount = 0;
    int episodeCount = 0; ///< In the library.
    int watchedCount = 0;
};

class AnimeListModel final : public LibraryListModel<AnimeItem> {
public:
    using LibraryListModel::LibraryListModel;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// Like setItems(), but views also keep their place if only new items
    /// came in between, which happens while anime are looked up.
    void merge(QList<AnimeItem> items);
};

} // namespace tempest
