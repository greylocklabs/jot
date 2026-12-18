#include "DesktopTextScale.h"
#include "KeyRouter.h"
#include "MediaLog.h"
#include "QuickCapture.h"
#include "ReleaseInfo.h"
#include "SettingsForeign.h"
#include "ToDoReminders.h"
#include "VaultController.h"
#include "greylock/ui/Theme.h"
#include "greylock/ui/Themes.h"
#include "jot/GitSync.h"
#include "jot/JotUrl.h"

#include "greylock/Autostart.h"
#include "greylock/Desktop.h"
#include "greylock/Identity.h"
#include "greylock/LogFile.h"
#include "greylock/Notifications.h"
#include "greylock/SingleInstance.h"
#include "greylock/StartAtLogin.h"
#include "greylock/Translations.h"
#include "greylock/Tray.h"
#include "greylock/UpdateCheck.h"
#include "greylock/ui/LiveQml.h"
#include "jot/Settings.h"

#include <QCommandLineParser>
#include <QDBusConnection>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

#if JOT_WEB_VIDEO
#include <QtWebEngineQuick/qtwebenginequickglobal.h>
#endif

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    // Started by SSH to give a key's passphrase for a sync, it answers and is done.
    {
        QStringList arguments;
        for (int i = 0; i < argc; ++i)
            arguments.append(QString::fromLocal8Bit(argv[i]));
        if (const std::optional<int> answered = jot::GitSync::answerAskpass(arguments))
            return *answered;
    }
    greylock::desktop::useDesktopFileDialogs();
#if JOT_WEB_VIDEO
    // Before the application exists, as Qt WebEngine asks, for the player web videos play in.
    QtWebEngineQuick::initialize();
#endif
    QGuiApplication app(argc, argv);
    // SSH asks this program for a key's passphrase, which a sync gives it.
    jot::GitSync::setAskpass(QCoreApplication::applicationFilePath());
    greylock::installTranslations(app);
    // The identity's folder name keeps Qt's own config and data folders apart for a
    // development build, and matches the CLI's.
    app.setApplicationName(greylock::identity::dirName());
    app.setApplicationDisplayName(greylock::identity::displayName());
    app.setApplicationVersion(QStringLiteral(JOT_VERSION));
    // Lets Wayland associate the window with the .desktop entry.
    app.setDesktopFileName(greylock::identity::appId());

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption themeOption(
        u"theme"_s, u"Built-in theme id or path to a theme file. Defaults to $JOT_THEME."_s,
        u"theme"_s, qEnvironmentVariable("JOT_THEME"));
    parser.addOption(themeOption);
    QCommandLineOption screenshotOption(
        u"screenshot"_s, u"Save the window to a PNG once it has rendered, then exit."_s, u"file"_s);
    parser.addOption(screenshotOption);
    QCommandLineOption sizeOption(u"size"_s, u"Window size in pixels, e.g. 1280x840."_s, u"size"_s);
    parser.addOption(sizeOption);
    QCommandLineOption vaultOption(u"vault"_s, u"Open this folder of notes, just this once."_s,
                                   u"folder"_s);
    parser.addOption(vaultOption);
    QCommandLineOption noteOption(
        u"note"_s, u"With --vault: show this note, by its path in the vault."_s, u"path"_s);
    parser.addOption(noteOption);
    QCommandLineOption tasksOption(u"tasks"_s, u"With --vault: show the tasks."_s);
    parser.addOption(tasksOption);
    QCommandLineOption trashOption(u"trash"_s, u"With --vault: show the trash."_s);
    parser.addOption(trashOption);
    QCommandLineOption backgroundOption(
        QString::fromLatin1(greylock::Autostart::kBackgroundOption),
        u"Start without showing the window, as when started at login."_s);
    parser.addOption(backgroundOption);
    QCommandLineOption quickAddOption(
        u"quick-add"_s,
        u"Open quick add to add a to-do, in the Jot already running if there is one. Bind a key "
        u"to this in the desktop's settings to add to-dos from anywhere."_s);
    parser.addOption(quickAddOption);
    parser.addPositionalArgument(
        u"link"_s,
        u"A jot:// link: jot://open?vault=<folder>&note=<path or title> opens a note, and "
        u"jot://capture?title=&url=&text= opens quick add with them, in the Jot already running "
        u"if there is one."_s,
        u"[link]"_s);
#ifdef JOT_LIVE_QML
    QCommandLineOption liveOption(
        u"live-qml"_s,
        u"Load QML from the source tree and reload it on save. Development builds only."_s);
    parser.addOption(liveOption);
#endif
    parser.process(app);
    QSize windowSize;
    if (parser.isSet(sizeOption)) {
        const QStringList parts = parser.value(sizeOption).split(u'x');
        windowSize = QSize(parts.value(0).toInt(), parts.value(1).toInt());
        if (parts.size() != 2 || windowSize.isEmpty()) {
            QTextStream(stderr) << "jot-gui: --size wants a size like 1280x840\n";
            return 2;
        }
    }
    greylock::logfile::install(u"jot-gui"_s);

    // A vault given for one run, as for screenshots, runs beside the Jot already open; anything
    // else hands over to that one, so reminders never come twice.
    const bool standalone = parser.isSet(vaultOption);
    greylock::SingleInstance single(greylock::identity::appId(), QDBusConnection::sessionBus());
    const QString kQuickAdd = u"jot:quick-add"_s;
    // The desktop lets a window come to the front only with a token it gave the launch, so a
    // launch that hands over passes its own on.
    const QString kActivationToken = u"jot:activation-token:"_s;
    QStringList handOver;
    if (parser.isSet(quickAddOption))
        handOver.append(kQuickAdd);
    // A jot:// link, as the desktop passes one, goes to the Jot already running.
    for (const QString &argument : parser.positionalArguments()) {
        if (jot::readJotUrl(argument))
            handOver.append(argument);
    }
    if (const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"); !token.isEmpty())
        handOver.append(kActivationToken + token);
    if (!standalone && !single.claim(handOver))
        return 0;

    // A vault given for one run, as for screenshots, leaves the user's settings alone.
    QTemporaryDir scratch;
    jot::Settings settings(parser.isSet(vaultOption) ? scratch.filePath(u"settings.ini"_s)
                                                     : jot::Settings::defaultPath());
    jot::SettingsForeign::s_instance = &settings;
    // Debug lines on request, from the developer settings.
    greylock::logfile::setDebug(settings.verboseLogging());
    QObject::connect(&settings, &jot::Settings::developerChanged, &settings, [&settings] {
        greylock::logfile::setDebug(settings.verboseLogging());
        jot::quietMediaLog(settings.verboseLogging());
    });
    // FFmpeg's own chatter, before any note with media opens.
    jot::quietMediaLog(settings.verboseLogging());
    jot::QuickCapture capture;
    jot::QuickCapture::s_instance = &capture;
    jot::VaultController vault(settings);
    jot::VaultController::setInstance(&vault);

    greylock::ui::Themes *themes = greylock::ui::Themes::instance();
    themes->setStore([&settings] { return settings.theme(); },
                     [&settings](const QString &theme) { settings.setTheme(theme); });
    QTextStream err(stderr);
    if (const QString theme = parser.value(themeOption); !theme.isEmpty()) {
        const QStringList errors = themes->applyForThisRun(theme);
        for (const QString &error : errors)
            err << "jot-gui: " << theme << ": " << error << "\n";
        if (!errors.isEmpty())
            return 1;
    } else {
        themes->restore();
    }
    for (const QString &warning : greylock::ui::Theme::instance()->warnings())
        err << "jot-gui: theme: " << warning << "\n";
    err.flush();

    // Text as large as the desktop draws its own, and the Text size setting on top. A run for
    // screenshots keeps the theme's own, so they look the same on any desktop.
    greylock::ui::Theme *theme = greylock::ui::Theme::instance();
    const auto userTextScale = [&settings, theme] {
        theme->setUserTextScale(settings.textScale() / 100.0);
    };
    userTextScale();
    QObject::connect(&settings, &jot::Settings::textScaleChanged, theme, userTextScale);
    jot::DesktopTextScale desktopText;
    QObject::connect(&desktopText, &jot::DesktopTextScale::scaleChanged, theme,
                     &greylock::ui::Theme::setDesktopTextScale);
    if (!parser.isSet(vaultOption))
        desktopText.start();

    if (parser.isSet(vaultOption)) {
        if (!vault.openPath(parser.value(vaultOption))) {
            err << "jot-gui: " << vault.error() << "\n";
            return 1;
        }
        vault.setCurrent(parser.value(noteOption));
        vault.setShowingTasks(parser.isSet(tasksOption));
        if (parser.isSet(trashOption))
            vault.setShowingTrash(true);
    } else {
        vault.openLast();
        // Today's note first, when Settings asks for it.
        if (settings.openTodayAtStart() && vault.isOpen() && vault.writable())
            vault.openDailyNote();
    }

    // Closing the window can leave Jot running in the tray, so reminders still come.
    const QString logo = u":/jot/assets/logo.png"_s;
    greylock::FreedesktopNotifications notifications(logo);
    jot::ToDoReminders reminders;
    greylock::Autostart autostart(
        greylock::identity::appId(), QCoreApplication::applicationFilePath(),
        QCoreApplication::translate("main", "Keeps Jot running for to-do reminders"));
    if (!standalone) {
        reminders.setup(&vault, &notifications, &settings);
        app.setQuitOnLastWindowClosed(!settings.keepRunning());
        greylock::StartAtLogin::instance()->setup(&autostart);
        QObject::connect(&settings, &jot::Settings::remindersChanged, &app, [&] {
            app.setQuitOnLastWindowClosed(!settings.keepRunning());
            // Starting at login only makes sense while Jot keeps running.
            if (!settings.keepRunning())
                greylock::StartAtLogin::instance()->setEnabled(false);
        });
    }

    // Basic style: everything visual comes from the theme, not a platform style.
    QQuickStyle::setStyle(u"Basic"_s);
    greylock::UpdateCheck updates;
    QQmlApplicationEngine engine;
    // "Jot Devel" for a development build, so the two windows are told apart.
    // Started at login, Jot waits hidden until it is opened or a reminder is clicked; that only
    // makes sense while it keeps running.
    const bool hidden = parser.isSet(backgroundOption) && settings.keepRunning() && !standalone;
    engine.setInitialProperties(
        {{u"title"_s, greylock::identity::displayName()}, {u"visible"_s, !hidden}});
    bool live = false;
#ifdef JOT_LIVE_QML
    // A QML mistake while editing should wait for the fix, not end the session.
    greylock::LiveQml liveQml(engine,
                              {{u"Jot.Ui"_s, QStringLiteral(JOT_SOURCE_DIR "/src/ui"),
                                QStringLiteral(JOT_BINARY_DIR "/Jot/Ui")}},
                              [&engine] { engine.loadFromModule("Jot.Ui", "Main"); });
    if (parser.isSet(liveOption)) {
        live = liveQml.start();
        if (!live)
            err << "jot-gui: live QML: " << liveQml.errorString() << "\n" << Qt::flush;
    }
#endif
    if (!live)
        QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
            [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Jot.Ui", "Main");

    // A vault given for one run, as for screenshots, never asks GitHub about releases.
    if (!parser.isSet(vaultOption)) {
        if (auto *release = engine.singletonInstance<jot::ReleaseInfo *>("Jot.Ui", "Release"))
            release->watchForUpdates(&settings, &updates);
    }

    auto *window = engine.rootObjects().isEmpty()
                       ? nullptr
                       : qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    // A second launch, a reminder or the tray brings the window back, and can ask it to do
    // something by its command's name.
    // `token`, from the desktop, lets the window come to the front over the one in use.
    const auto showWindow = [&engine](const QString &command = {}, const QString &token = {}) {
        if (engine.rootObjects().isEmpty())
            return;
        // Qt's Wayland activation takes the token from here, once.
        if (!token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
        // Looked up each time: live QML replaces the window.
        QObject *root = engine.rootObjects().first();
        if (auto *shown = qobject_cast<QQuickWindow *>(root)) {
            shown->show();
            shown->raise();
            shown->requestActivate();
        }
        if (!command.isEmpty())
            QMetaObject::invokeMethod(root, "run", Q_ARG(QVariant, command));
    };
    // A jot:// link opens its note, or quick add with what it captures, which nothing is
    // written from until it is added.
    const auto followLink = [&](const QString &link, const QString &token) {
        const std::optional<jot::JotUrl> url = jot::readJotUrl(link);
        if (!url)
            return;
        if (url->kind == jot::JotUrl::Capture) {
            showWindow({}, token);
            if (!engine.rootObjects().isEmpty())
                QMetaObject::invokeMethod(engine.rootObjects().first(), "capture",
                                          Q_ARG(QVariant, url->captured()));
            return;
        }
        // Another vault only when it is one, and the note looked for only once it is open.
        if (!url->vault.isEmpty() &&
            (!vault.isOpen() || QDir(vault.root()) != QDir(QDir::cleanPath(url->vault))) &&
            !vault.openLinkedVault(QDir::cleanPath(url->vault))) {
            showWindow({}, token);
            return;
        }
        if (const QString path = vault.notePathFor(url->note); !path.isEmpty()) {
            vault.setShowingTasks(false);
            vault.setShowingTrash(false);
            vault.setCurrent(path);
        }
        showWindow({}, token);
    };
    QObject::connect(&single, &greylock::SingleInstance::activated, &engine, [&] { showWindow(); });
    // Quick add from anywhere: the desktop's key, or a key bound to jot-gui --quick-add.
    QObject::connect(&single, &greylock::SingleInstance::opened, &engine,
                     [&](const QStringList &uris) {
                         QString token;
                         for (const QString &uri : uris) {
                             if (uri.startsWith(kActivationToken))
                                 token = uri.mid(kActivationToken.size());
                         }
                         showWindow(uris.contains(kQuickAdd) ? u"quickAdd"_s : QString(), token);
                         for (const QString &uri : uris) {
                             if (uri.startsWith(u"jot:"_s) && !uri.startsWith(u"jot:quick-add"_s) &&
                                 !uri.startsWith(kActivationToken))
                                 followLink(uri, token);
                         }
                     });
    QObject::connect(&capture, &jot::QuickCapture::activated, &engine,
                     [&](const QString &token) { showWindow(u"quickAdd"_s, token); });
    // Other commands with keys from anywhere show the window and run there.
    QObject::connect(&capture, &jot::QuickCapture::commandActivated, &engine,
                     [&](const QString &id, const QString &token) {
                         showWindow(id == u"showWindow"_s ? QString() : id, token);
                     });
    const auto globalCommands = [&settings] {
        QHash<QString, QString> labels;
        for (const QVariant &each : jot::KeyRouter::commands({}, {}))
            labels.insert(each.toMap().value(u"id"_s).toString(),
                          each.toMap().value(u"label"_s).toString());
        labels.insert(u"showWindow"_s, QCoreApplication::translate("main", "Show Jot's window"));
        QList<std::pair<QString, QString>> commands;
        for (const QString &id : settings.globalShortcuts()) {
            if (labels.contains(id))
                commands.append({id, labels.value(id)});
        }
        return commands;
    };
    if (!standalone) {
        capture.setWanted(settings.quickCaptureKey());
        capture.setCommands(globalCommands());
        QObject::connect(&settings, &jot::Settings::quickCaptureKeyChanged, &capture,
                         [&] { capture.setWanted(settings.quickCaptureKey()); });
        QObject::connect(&settings, &jot::Settings::globalShortcutsChanged, &capture,
                         [&] { capture.setCommands(globalCommands()); });
    }
    if (parser.isSet(quickAddOption))
        QTimer::singleShot(0, &engine, [&] { showWindow(u"quickAdd"_s); });
    for (const QString &argument : parser.positionalArguments())
        QTimer::singleShot(0, &engine, [&, argument] { followLink(argument, {}); });
    QObject::connect(&reminders, &jot::ToDoReminders::openRequested, &engine,
                     [&](const QString &path, int line) {
                         vault.setShowingTasks(false);
                         vault.openAt(path, line);
                         showWindow();
                     });
    QObject::connect(&reminders, &jot::ToDoReminders::todayRequested, &engine, [&] {
        settings.setTasksView(u"today"_s);
        vault.setShowingTasks(true);
        showWindow();
    });

    // While Jot keeps running without its window, the tray shows it is there.
    greylock::TrayItem tray(QDBusConnection::sessionBus(), logo);
    if (!standalone) {
        tray.setMenu({{u"open"_s, QCoreApplication::translate("main", "Open Jot")},
                      {u"add"_s, QCoreApplication::translate("main", "Add a to-do")},
                      {},
                      {u"quit"_s, QCoreApplication::translate("main", "Quit Jot")}});
        tray.setVisible(settings.keepRunning());
        QObject::connect(&settings, &jot::Settings::remindersChanged, &tray,
                         [&] { tray.setVisible(settings.keepRunning()); });
        QObject::connect(&tray, &greylock::TrayItem::activated, &engine, [&] { showWindow(); });
        QObject::connect(&tray, &greylock::TrayItem::triggered, &engine, [&](const QString &key) {
            if (key == u"open")
                showWindow();
            else if (key == u"add")
                showWindow(u"quickAdd"_s);
            else if (key == u"quit") {
                // Edits waiting for Save are asked about in the window.
                if (vault.asksBeforeLeaving())
                    showWindow();
                vault.quit();
            }
        });
    }

    if (windowSize.isValid() && window)
        window->resize(windowSize);

    if (const QString screenshot = parser.value(screenshotOption); !screenshot.isEmpty()) {
        if (!window)
            return 1;
        QTimer::singleShot(1000, window, [window, screenshot] {
            QCoreApplication::exit(window->grabWindow().save(screenshot) ? 0 : 1);
        });
    }
    return app.exec();
}
