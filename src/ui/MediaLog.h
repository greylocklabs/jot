#pragma once

namespace jot {

/// Quiets FFmpeg's own output, its stream descriptions and hardware decoder fallbacks, which Qt
/// Multimedia lets it print while media plays, unless `verbose` or Qt's logging rules ask for
/// `qt.multimedia.ffmpeg`. A file that cannot be played is still told by Qt's own warnings.
void quietMediaLog(bool verbose);

} // namespace jot
