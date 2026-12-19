#pragma once

#include "Library/LibraryTypes.h"
#include "Library/StatsTypes.h"

#include <QDateTime>
#include <QObject>
#include <QVariantList>

namespace tempest {

class StoreRunner;

/// Statistics about what was played on this computer. Spotify is not part of
/// them, because its songs are never recorded.
class StatsController : public QObject {
    Q_OBJECT
    Q_PROPERTY(Range range READ range WRITE setRange NOTIFY rangeChanged)
    /// Only while this is set, new plays update the numbers.
    Q_PROPERTY(bool active READ isActive WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(double musicMs READ musicMs NOTIFY changed)
    Q_PROPERTY(double videoMs READ videoMs NOTIFY changed)
    Q_PROPERTY(double youTubeMs READ youTubeMs NOTIFY changed)
    /// Each with label, name, music, video and youTube (milliseconds).
    Q_PROPERTY(QVariantList bars READ bars NOTIFY changed)
    /// Each with title, subtitle, artworkKey, plays, playedMs and trackId.
    Q_PROPERTY(QVariantList tracks READ tracks NOTIFY changed)
    Q_PROPERTY(QVariantList artists READ artists NOTIFY changed)
    Q_PROPERTY(QVariantList albums READ albums NOTIFY changed)
    Q_PROPERTY(QVariantList videos READ videos NOTIFY changed)

public:
    enum Range { Week, Month, Year, AllTime };
    Q_ENUM(Range)

    /// A day, month or year of the chart.
    struct Bar {
        QDate start;
        QString label;
        QString name; ///< In full, for the details.
        qint64 ms[3] = {}; ///< By PlaySource.
    };

    /// The runner must outlive the controller.
    explicit StatsController(StoreRunner &runner, QObject *parent = nullptr);

    Range range() const { return m_range; }
    void setRange(Range range);
    bool isActive() const { return m_active; }
    void setActive(bool active);
    double musicMs() const { return total(PlaySource::Music); }
    double videoMs() const { return total(PlaySource::Video); }
    double youTubeMs() const { return total(PlaySource::YouTube); }
    QVariantList bars() const;
    QVariantList tracks() const { return listOf(m_stats.tracks); }
    QVariantList artists() const { return listOf(m_stats.artists); }
    QVariantList albums() const { return listOf(m_stats.albums); }
    QVariantList videos() const { return listOf(m_stats.videos); }

    void reload();
    /// Plays the top songs, starting with the given one.
    Q_INVOKABLE void playTrack(int row);

    /// The empty bars of a range that ends today. The first play only matters
    /// for AllTime: months, or years if there would be too many months.
    static QList<Bar> barsFor(Range range, QDate today, QDate firstPlay = {});
    /// Adds the plays to the bars they started in.
    static void fill(QList<Bar> &bars, const QList<PlayedTime> &plays);

signals:
    void rangeChanged();
    void activeChanged();
    void changed();
    void playRequested(const QList<tempest::TrackItem> &tracks, int index);

private:
    double total(PlaySource source) const;
    static QVariantList listOf(const QList<RankedItem> &items);

    StoreRunner &m_runner;
    Range m_range = Month;
    bool m_active = false;
    ListeningStats m_stats;
    QList<Bar> m_bars;
};

} // namespace tempest
