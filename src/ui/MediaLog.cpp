#include "MediaLog.h"

#include <QAudioDevice>
#include <QLoggingCategory>
#include <QMediaDevices>

#ifdef Q_OS_UNIX
#include <dlfcn.h>
#endif

namespace jot {

void quietMediaLog(bool verbose)
{
#ifdef Q_OS_UNIX
    // Asking for a device loads Qt's media backend, and FFmpeg with it, if nothing has yet.
    QMediaDevices::defaultAudioOutput();
    // FFmpeg is Qt's to load, so its level is set through the symbol it brings, not a link.
    using SetLevel = void (*)(int);
    const auto setLevel = reinterpret_cast<SetLevel>(dlsym(RTLD_DEFAULT, "av_log_set_level"));
    if (!setLevel)
        return;
    const QLoggingCategory ffmpeg("qt.multimedia.ffmpeg");
    // AV_LOG_INFO, FFmpeg's own default, or AV_LOG_FATAL.
    setLevel(verbose || ffmpeg.isDebugEnabled() ? 32 : 8);
#else
    Q_UNUSED(verbose);
#endif
}

} // namespace jot
