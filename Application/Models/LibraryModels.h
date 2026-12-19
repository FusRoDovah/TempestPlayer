#pragma once

#include "Library/LibraryTypes.h"

#include <QAbstractListModel>

#include <algorithm>

namespace tempest {

/// A read-only list whose content is replaced as a whole.
template <typename Item>
class LibraryListModel : public QAbstractListModel {
public:
    using QAbstractListModel::QAbstractListModel;

    const QList<Item> &items() const { return m_items; }

    void setItems(QList<Item> items)
    {
        // Views keep their place if the same items only got new details.
        if (std::ranges::equal(items, m_items, {}, &Item::id, &Item::id)) {
            m_items = std::move(items);
            if (!m_items.isEmpty())
                emit dataChanged(index(0), index(static_cast<int>(m_items.size()) - 1));
            return;
        }
        beginResetModel();
        m_items = std::move(items);
        endResetModel();
    }

    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(m_items.size());
    }

protected:
    QList<Item> m_items;
};

class GroupListModel final : public LibraryListModel<GroupItem> {
public:
    using LibraryListModel::LibraryListModel;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
};

class TrackListModel : public LibraryListModel<TrackItem> {
public:
    using LibraryListModel::LibraryListModel;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
};

/// For example "FLAC 24-bit · 96 kHz".
QString qualityText(const TrackItem &track);
/// For example "1080p HEVC".
QString videoQualityText(int width, int height, const QString &codec);

} // namespace tempest
