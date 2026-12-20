#include "TagReader.h"

#include "Library/ArtistNames.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include <taglib/fileref.h>
#include <taglib/flacproperties.h>
#include <taglib/mp4properties.h>
#include <taglib/mpegproperties.h>
#include <taglib/opusproperties.h>
#include <taglib/tpropertymap.h>
#include <taglib/vorbisproperties.h>
#include <taglib/wavproperties.h>

namespace tempest {
namespace {

/// TagLib passes the path straight to Windows, which needs a prefix for long ones.
std::wstring nativePath(const QString &path)
{
    QString native = QDir::toNativeSeparators(path);
    if (native.size() >= 248 && !native.startsWith(QLatin1String("\\\\?\\"))) {
        native = native.startsWith(QLatin1String("\\\\"))
            ? QStringLiteral("\\\\?\\UNC\\") + native.sliced(2)
            : QStringLiteral("\\\\?\\") + native;
    }
    return native.toStdWString();
}

QString toQt(const TagLib::String &text)
{
    return QString::fromStdWString(text.toWString()).trimmed();
}

QStringList values(const TagLib::PropertyMap &tags, const char *key)
{
    QStringList result;
    for (const TagLib::String &value : tags[key]) {
        const QString text = toQt(value);
        if (!text.isEmpty() && !result.contains(text))
            result.append(text);
    }
    return result;
}

QString firstValue(const TagLib::PropertyMap &tags, const char *key)
{
    return values(tags, key).value(0);
}

/// Reads the number at the start of "3", "03/12" or "2026-12-16".
int leadingNumber(const QString &text)
{
    static const QRegularExpression digits(QStringLiteral("^\\d{1,6}"));
    return digits.match(text).captured().toInt();
}

/// Reads "-2.40 dB" or "0.98".
std::optional<double> decimal(const QString &text)
{
    bool ok = false;
    const double value = text.section(u' ', 0, 0).toDouble(&ok);
    return ok ? std::optional(value) : std::nullopt;
}

void readAudioProperties(const TagLib::AudioProperties *audio, TrackMetadata &track)
{
    track.durationMs = audio->lengthInMilliseconds();
    track.bitrate = audio->bitrate();
    track.sampleRate = audio->sampleRate();
    track.channels = audio->channels();

    if (const auto *flac = dynamic_cast<const TagLib::FLAC::Properties *>(audio)) {
        track.codec = QStringLiteral("FLAC");
        track.bitDepth = flac->bitsPerSample();
    } else if (const auto *wav = dynamic_cast<const TagLib::RIFF::WAV::Properties *>(audio)) {
        track.codec = QStringLiteral("WAV");
        track.bitDepth = wav->bitsPerSample();
    } else if (const auto *mp4 = dynamic_cast<const TagLib::MP4::Properties *>(audio)) {
        const bool isAlac = mp4->codec() == TagLib::MP4::Properties::ALAC;
        track.codec = isAlac ? QStringLiteral("ALAC") : QStringLiteral("AAC");
        track.bitDepth = isAlac ? mp4->bitsPerSample() : 0;
    } else if (const auto *mpeg = dynamic_cast<const TagLib::MPEG::Properties *>(audio)) {
        track.codec = mpeg->isADTS() ? QStringLiteral("AAC") : QStringLiteral("MP3");
    } else if (dynamic_cast<const TagLib::Ogg::Opus::Properties *>(audio)) {
        track.codec = QStringLiteral("Opus");
    } else if (dynamic_cast<const TagLib::Vorbis::Properties *>(audio)) {
        track.codec = QStringLiteral("Vorbis");
    }
}

QByteArray frontCover(const TagLib::FileRef &file)
{
    QByteArray fallback;
    for (const TagLib::VariantMap &picture : file.complexProperties("PICTURE")) {
        const TagLib::ByteVector data = picture.value("data").toByteVector();
        if (data.isEmpty())
            continue;
        const QByteArray bytes(data.data(), static_cast<qsizetype>(data.size()));
        if (picture.value("pictureType").toString() == "Front Cover")
            return bytes;
        if (fallback.isEmpty())
            fallback = bytes;
    }
    return fallback;
}

} // namespace

std::optional<TrackMetadata> readTags(const QString &path)
{
    const std::wstring native = nativePath(path);
    const TagLib::FileRef file(native.c_str());
    if (file.isNull() || !file.file()->isValid() || !file.audioProperties())
        return std::nullopt;

    TrackMetadata track;
    readAudioProperties(file.audioProperties(), track);
    if (track.codec.isEmpty() || track.durationMs <= 0)
        return std::nullopt;

    const TagLib::PropertyMap tags = file.properties();
    track.title = firstValue(tags, "TITLE");
    // Taggers such as beets and TempestDL list each artist in ARTISTS, and
    // all of them in one text in ARTIST.
    QStringList artists = values(tags, "ARTISTS");
    track.artists = separateArtists(artists.isEmpty() ? values(tags, "ARTIST") : artists);
    track.albumArtist = firstValue(tags, "ALBUMARTIST");
    track.album = firstValue(tags, "ALBUM");
    track.genres = values(tags, "GENRE");
    track.isCompilation = firstValue(tags, "COMPILATION") == u"1";
    track.year = leadingNumber(firstValue(tags, "DATE"));
    track.discNumber = leadingNumber(firstValue(tags, "DISCNUMBER"));
    track.trackNumber = leadingNumber(firstValue(tags, "TRACKNUMBER"));
    track.trackGain = decimal(firstValue(tags, "REPLAYGAIN_TRACK_GAIN"));
    track.trackPeak = decimal(firstValue(tags, "REPLAYGAIN_TRACK_PEAK"));
    track.albumGain = decimal(firstValue(tags, "REPLAYGAIN_ALBUM_GAIN"));
    track.albumPeak = decimal(firstValue(tags, "REPLAYGAIN_ALBUM_PEAK"));
    if (track.title.isEmpty())
        track.title = QFileInfo(path).completeBaseName();
    track.artwork = frontCover(file);
    return track;
}

QString readLyrics(const QString &path)
{
    const std::wstring native = nativePath(path);
    const TagLib::FileRef file(native.c_str(), false);
    if (file.isNull() || !file.file()->isValid())
        return {};
    QString longest;
    for (const auto &[key, texts] : file.properties()) {
        // Some taggers add a description: "LYRICS:XXX".
        const TagLib::String name = key.upper();
        if (!name.startsWith("LYRICS") && name != "UNSYNCEDLYRICS" && name != "SYNCEDLYRICS")
            continue;
        for (const TagLib::String &text : texts) {
            // Some taggers leave a field with nothing but zeros.
            const QString words = toQt(text).remove(QChar::Null).trimmed();
            if (words.size() > longest.size())
                longest = words;
        }
    }
    return longest;
}

} // namespace tempest
