#pragma once

#include "Playback/AudioTypes.h"

#include <QByteArray>
#include <QList>

namespace tempest {

/// How many dB the loudest frequency gains. The sound is lowered by this much
/// first, so that raising bands never distorts loud music.
double equalizerPeakDb(const EqualizerGains &gains);

/// The equalizer as a value for mpv's "af" option.
QByteArray equalizerFilter(const EqualizerGains &gains);

/// The mpv commands that turn a running equalizer into this one, without the
/// clicks that replacing the filter would cause.
QList<QList<QByteArray>> equalizerCommands(const EqualizerGains &gains);

} // namespace tempest
