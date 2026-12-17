#pragma once

#include "Library/IVideoFiles.h"
#include "MpvHandle.h"

#include <QTemporaryDir>

namespace tempest {

/// Reads a video's details and a picture from it, without showing anything.
/// Use one object per thread.
class VideoProbe final : public IVideoFiles {
public:
    std::optional<VideoMetadata> readVideo(const QString &path) override;

private:
    bool open(const QString &path);
    QByteArray takePicture();

    MpvHandle m_mpv; ///< Created when the first video is read.
    QTemporaryDir m_pictures;
};

} // namespace tempest
