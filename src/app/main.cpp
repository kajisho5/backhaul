#include <QCommandLineParser>
#include "dictionary_translator.h"

#include <cmath>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QSysInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <qqml.h>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>
#include <atomic>
#include <cstdio>
#include <memory>

#include "app_state.h"
#include "audio_controller.h"
#include "check_controller.h"
#include "cursor_item.h"
#include "demo_source.h"
#include "file_pick.h"
#include "frame_item.h"
#include "frame_store.h"
#include "licence_controller.h"
#include "log_controller.h"
#include "diagnostics.h"
#include "meeting_controller.h"
#include "menu_state.h"
#include "osc_controller.h"
#include "plugin_controller.h"
#include "plugins/plugin_host.h"
#include "project_controller.h"
#include "return_controller.h"
#include "settings_saver.h"
#include "snapshot_controller.h"
#include "system_facts.h"
#include "update/updater.h"
#include "update_controller.h"
#include "video/display_rates.h"
#include "watchdog.h"

int main(int argc, char* argv[]) {
  // The watcher (see watchdog.h) is a run of this program that only waits for another one.
  int watcherCode = 0;
  if (watchdog::ranAsWatcher(argc, argv, &watcherCode)) return watcherCode;

  QGuiApplication qtApp(argc, argv);
  QGuiApplication::setApplicationName(QStringLiteral("backhaul"));
  QGuiApplication::setApplicationVersion(QStringLiteral(BACKHAUL_VERSION));
  QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/icon-256.png")));

  QCommandLineParser args;
  args.addHelpOption();
  args.addVersionOption();
  const QCommandLineOption demoOpt(QStringLiteral("demo"), QStringLiteral("Show made-up people instead of a meeting."));
  const QCommandLineOption shotOpt(QStringLiteral("screenshot"),
                                   QStringLiteral("Save a picture of the operator screen to <file> and quit."),
                                   QStringLiteral("file"));
  const QCommandLineOption sizeOpt(QStringLiteral("window-size"),
                                   QStringLiteral("Open the window at <width>x<height>, for example 1280x720."),
                                   QStringLiteral("size"));
  args.addOption(demoOpt);
  args.addOption(shotOpt);
  args.addOption(sizeOpt);
  const QCommandLineOption pageOpt(QStringLiteral("settings"),
                                   QStringLiteral("Start on a settings page: zoom, slots, audio, video, return, project, look or software."), QStringLiteral("page"));
  args.addOption(pageOpt);
  const QCommandLineOption languageOpt(QStringLiteral("language"), QStringLiteral("For pictures: en or ja."), QStringLiteral("en|ja"));
  args.addOption(languageOpt);
  const QCommandLineOption returnOpt(QStringLiteral("return"),
                                     QStringLiteral("For pictures of the all-in-one role: select the return tile, sending on or off."),
                                     QStringLiteral("on|off"));
  args.addOption(returnOpt);
  const QCommandLineOption updateOpt(QStringLiteral("update"),
                                     QStringLiteral("For pictures: show <version> as a newer version that was found."),
                                     QStringLiteral("version"));
  args.addOption(updateOpt);
  const QCommandLineOption resumeOpt(QStringLiteral("resume"), QStringLiteral("Started again after a crash: go back into the meeting this PC was in."));
  args.addOption(resumeOpt);
  const QCommandLineOption lockOpt(QStringLiteral("locked"), QStringLiteral("For pictures: start with the show lock on."));
  args.addOption(lockOpt);
  const QCommandLineOption recoverOpt(QStringLiteral("recover"), QStringLiteral("For pictures: show the \"coming back\" strip with sample lines."));
  args.addOption(recoverOpt);
  const QCommandLineOption arrivalOpt(QStringLiteral("arrival-sample"), QStringLiteral("For pictures: show the \"someone came in\" strip with a sample name."));
  args.addOption(arrivalOpt);
  const QCommandLineOption lossImageOpt(QStringLiteral("loss-image"),
                                        QStringLiteral("For pictures: slot 1 has lost its line and shows this picture file as its stand-in image."),
                                        QStringLiteral("file"));
  args.addOption(lossImageOpt);
  const QCommandLineOption cursorOpt(QStringLiteral("share-cursor-sample"),
                                     QStringLiteral("For pictures: the slide shows this picture file, with the arrow for the sharer's pointer on and moving a little."),
                                     QStringLiteral("file"));
  args.addOption(cursorOpt);
  const QCommandLineOption oscOpt(QStringLiteral("osc-sample"), QStringLiteral("For pictures: switch OSC remote control on with sample settings."));
  args.addOption(oscOpt);
  const QCommandLineOption roleOpt(QStringLiteral("role"),
                                   QStringLiteral("Start in a role: all, camera, twoshot, slide, audio or return; \"ask\" shows the role question."),
                                   QStringLiteral("role"));
  args.addOption(roleOpt);
  const QCommandLineOption textSizeOpt(QStringLiteral("text-size"), QStringLiteral("For pictures: standard, large or xlarge."),
                                       QStringLiteral("size"));
  args.addOption(textSizeOpt);
  const QCommandLineOption contrastOpt(QStringLiteral("high-contrast"), QStringLiteral("For pictures: the high-contrast colours."));
  args.addOption(contrastOpt);
  const QCommandLineOption touchOpt(QStringLiteral("touch"), QStringLiteral("For pictures: big buttons."));
  args.addOption(touchOpt);
  const QCommandLineOption tagsOpt(QStringLiteral("show-tags"), QStringLiteral("For pictures: show the number and name over the outputs."));
  args.addOption(tagsOpt);
  const QCommandLineOption menuOpt(QStringLiteral("menu"), QStringLiteral("For pictures: open a menu of the top bar: file, settings or help."), QStringLiteral("menu"));
  args.addOption(menuOpt);
  args.process(qtApp);
  if (args.isSet(roleOpt)) {
    const QString role = args.value(roleOpt);
    if (role != QStringLiteral("all") && role != QStringLiteral("camera") && role != QStringLiteral("twoshot") &&
        role != QStringLiteral("slide") && role != QStringLiteral("audio") && role != QStringLiteral("return") &&
        role != QStringLiteral("ask")) {
      std::fprintf(stderr, "--role wants all, camera, twoshot, slide, audio, return or ask\n");
      return 5;
    }
  }

  if (args.isSet(textSizeOpt)) {
    backhaul::TextSize size = backhaul::TextSize::Standard;
    if (!backhaul::parseTextSize(args.value(textSizeOpt).toStdString(), &size)) {
      std::fprintf(stderr, "--text-size wants standard, large or xlarge\n");
      return 5;
    }
  }

  // English unless the settings say Japanese. Installed before anything makes a text, so
  // that names made up for a first start are English too.
  DictionaryTranslator english;
  QCoreApplication::installTranslator(&english);

  AppState state;
  std::unique_ptr<SettingsSaver> saver;
  if (args.isSet(demoOpt)) {
    // Made-up people: nothing is read from or written to the settings file.
    loadDemo(state);
    if (args.isSet(lossImageOpt)) {
      state.setLossImage(0, args.value(lossImageOpt));
      state.setLossPolicy(0, 2);
      state.slotList()->update(0, [](SlotRow& r) { r.situation.connected = false; });
    }
  } else {
    saver = std::make_unique<SettingsSaver>(state, SettingsSaver::defaultPath());
    state.savesSettings_ = true;
    if (saver->load() == SettingsSaver::LoadResult::Unreadable) {
      state.notice_ = saver->asidePath().isEmpty()
                          ? T("設定ファイルを読めませんでした。初期設定で動いています（保存はしません）")
                          : T("設定ファイルを読めなかったため、初期設定に戻しました（元のファイルは残してあります）");
    }
    state.notifyChanged();
    QObject::connect(&qtApp, &QCoreApplication::aboutToQuit, saver.get(), [&saver] { saver->flush(); });
  }

  if (args.isSet(roleOpt)) {
    if (args.value(roleOpt) != QStringLiteral("ask")) state.setRole(args.value(roleOpt));
  } else if (args.isSet(demoOpt)) {
    state.setRole(QStringLiteral("all"));  // the demo shows the full operator screen unless told otherwise
  }

  // Demo mode never joins a meeting and never touches saved credentials.
  const bool demo = args.isSet(demoOpt);
  FrameStore frames;
  FrameItem::setStore(&frames);
  qmlRegisterType<FrameItem>("Backhaul.Video", 1, 0, "FrameItem");
  CursorItem::setStore(&frames);
  qmlRegisterType<CursorItem>("Backhaul.Video", 1, 0, "CursorItem");
  MeetingController meeting(state, frames, demo ? nullptr : backhaul::makeMeetingClient(),
                            demo ? nullptr : makeCredentialStore());
  // For pictures: a made-up slide with a pointer moving over it, as a share would bring it.
  QTimer demoPointer;
  if (demo && args.isSet(cursorOpt)) {
    const QImage slide(args.value(cursorOpt));
    const int row = state.shareRow();
    if (slide.isNull() || row < 0) {
      std::fprintf(stderr, "--share-cursor-sample: could not read %s\n", qPrintable(args.value(cursorOpt)));
      return 5;
    }
    frames.put(row, slide.convertToFormat(QImage::Format_RGB32));
    state.setShareCursor(true);
    int step = 0;
    auto move = [&frames, row, slide, step]() mutable {
      // A small made-up circle near the right of the tallest bar of the sample picture.
      const double a = static_cast<double>(step++) * 0.35;
      frames.putCursor(row, static_cast<int>(slide.width() * 0.645 + 6.0 * std::cos(a)),
                       static_cast<int>(slide.height() * 0.30 + 6.0 * std::sin(a)));
    };
    move();
    QObject::connect(&demoPointer, &QTimer::timeout, &demoPointer, move);
    demoPointer.start(200);
  }

  // Licence and Zoom sign-in. BACKHAUL_GATE_URL points a test set-up at another server.
  const QString gateUrl = qEnvironmentVariable("BACKHAUL_GATE_URL", QStringLiteral(BACKHAUL_GATE_URL));
  LicenceController licence(demo ? nullptr : makeGateClient(gateUrl),
                            demo ? nullptr : makeSecretStore(QStringLiteral("backhaul/licence")),
                            QSysInfo::machineHostName(), [](const QUrl& url) { return QDesktopServices::openUrl(url); });
  meeting.setLicence(&licence);
  licence.refresh();
  if (!demo) meeting.setResumeStore(makeSecretStore(QStringLiteral("backhaul/resume")));

  // While the operator has paused sending, the sound stays here too. Declared before
  // `audio` so that it is still there when audio's sending thread makes its last call.
  std::atomic<bool> sendPaused{false};
  AudioController audio(state, demo ? nullptr : backhaul::makeAudioOutput(),
                        demo ? nullptr : backhaul::makeAsioOutput(), demo ? nullptr : backhaul::makeAudioInput());
  // `meeting` is created before `audio` and so outlives it and its sending thread.
  audio.setSender([&meeting, &sendPaused](const std::int16_t* samples, std::size_t frames, int channels) {
    return !sendPaused.load(std::memory_order_relaxed) && meeting.sendAudio(samples, frames, channels);
  });
  // Plug-ins. The rows they sit in belong to `audio`, which is created first and so is
  // still there when this object takes its plug-ins out of them at the end.
  PluginController plugins(state, audio.mixer(), audio.micEffects(), demo ? nullptr : backhaul::makePluginHost(),
                           demo ? QString() : QFileInfo(SettingsSaver::defaultPath()).absolutePath());
  if (!demo) {
    plugins.restore();
    // The plug-ins' own settings are asked for once more right before the last save.
    QObject::connect(&qtApp, &QCoreApplication::aboutToQuit, &plugins, [&plugins, &saver] {
      plugins.capture();
      if (saver != nullptr) saver->flush();
    });
    audio.startSaved();
  }

  SnapshotController snapshots(state, frames);
  ReturnController returning(state, frames, demo ? nullptr : backhaul::makeVideoInput());
  returning.setSender([&meeting](const std::uint8_t* i420, int width, int height) {
    return meeting.sendVideo(i420, width, height);
  });
  if (!demo) returning.startSaved();
  QObject::connect(&returning, &ReturnController::changed, &qtApp,
                   [&returning, &sendPaused] { sendPaused = returning.paused(); });
  meeting.setMixer(audio.mixer());
  ProjectController project(state, plugins, [&audio, &returning] {
    audio.reloadSaved();
    returning.reloadSaved();
  });

  // Updates. The demo neither looks on the web nor installs anything.
  UpdateController update(state, QStringLiteral(BACKHAUL_VERSION), QUrl(QStringLiteral(BACKHAUL_UPDATE_LATEST_URL)),
                          demo ? nullptr : backhaul::makeUpdater(), demo ? UpdateController::Fetch() : makeNetworkFetch(&qtApp));
  // While this PC is in a meeting (or coming back to one) Windows may neither sleep nor
  // switch the screens off; outside meetings it is left to do as it is set up.
  const auto tellUpdate = [&update, &meeting, demo] {
    update.setInMeeting(meeting.busy());
    if (!demo) keepAwake(meeting.busy());
  };
  QObject::connect(&meeting, &MeetingController::changed, &update, tellUpdate);
  tellUpdate();
  // The installer is about to run: leave like on a normal quit, so that everything is saved.
  QObject::connect(&update, &UpdateController::closeRequested, &qtApp, &QCoreApplication::quit);
  // The check before the show. The demo shows a sample result.
  CheckController check(state, meeting, demo ? nullptr : &licence, demo ? nullptr : &audio, demo ? nullptr : &update);
  if (demo) check.showForPicture();
  // The show log watches the meeting, the people in it and the audio device.
  LogController showLog(state, meeting, &audio);
  DiagnosticsController diagnostics(state, QStringLiteral(BACKHAUL_VERSION), &meeting, &audio, &licence, &update, &showLog);
  OscController osc(state, demo ? nullptr : makeSecretStore(QStringLiteral("backhaul/osc")));
  if (args.isSet(updateOpt)) {
    update.showForPicture(args.value(updateOpt));
  } else if (!args.isSet(shotOpt)) {
    update.start();
  }

  // (Made before the engine, so that it is still there while the engine takes the screens down.)
  // What the menu bar may do now: asked again whenever the meeting, the log or the lock changes.
  MenuState menu(state, {[&meeting] { return meeting.busy(); }, [&showLog] { return showLog.count(); }, [] { return canPickFiles(); }});
  QObject::connect(&meeting, &MeetingController::changed, &menu, &MenuState::refresh);
  QObject::connect(&showLog, &LogController::changed, &menu, &MenuState::refresh);
  QQmlApplicationEngine engine;
  const auto applyLanguage = [&state, &english, &engine] {
    if (state.language() == QStringLiteral("ja")) {
      QCoreApplication::removeTranslator(&english);
    } else {
      QCoreApplication::installTranslator(&english);
    }
    state.retranslateTexts();  // texts the C++ side wrote follow too (the monitor table)
    engine.retranslate();  // texts already on screen follow at once
  };
  QObject::connect(&state, &AppState::languageChanged, &qtApp, applyLanguage);
  if (args.isSet(languageOpt)) state.setLanguage(args.value(languageOpt));
  applyLanguage();
  if (args.isSet(oscOpt)) {
    state.setOscAllow(QStringLiteral("192.168.10.5, 192.168.10.0/24"));
    osc.setPassword(QStringLiteral("sample-pass-1"));
    osc.setEnabled(true);
  }
  engine.rootContext()->setContextProperty(QStringLiteral("meeting"), &meeting);
  engine.rootContext()->setContextProperty(QStringLiteral("audio"), &audio);
  engine.rootContext()->setContextProperty(QStringLiteral("snapshots"), &snapshots);
  engine.rootContext()->setContextProperty(QStringLiteral("returning"), &returning);
  engine.rootContext()->setContextProperty(QStringLiteral("licence"), &licence);
  engine.rootContext()->setContextProperty(QStringLiteral("plugins"), &plugins);
  engine.rootContext()->setContextProperty(QStringLiteral("project"), &project);
  engine.rootContext()->setContextProperty(QStringLiteral("updates"), &update);  // not "update": every QML item has a function of that name
  engine.rootContext()->setContextProperty(QStringLiteral("osc"), &osc);
  engine.rootContext()->setContextProperty(QStringLiteral("check"), &check);
  engine.rootContext()->setContextProperty(QStringLiteral("showLog"), &showLog);
  engine.rootContext()->setContextProperty(QStringLiteral("diagnostics"), &diagnostics);
  engine.rootContext()->setContextProperty(QStringLiteral("menuState"), &menu);
  engine.rootContext()->setContextProperty(QStringLiteral("app"), &state);
  QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &qtApp,
                   [] { QCoreApplication::exit(2); }, Qt::QueuedConnection);
  engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Backhaul/qml/Main.qml")));
  if (engine.rootObjects().isEmpty()) return 2;

  auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
  if (window == nullptr) {
    std::fprintf(stderr, "the main window was not created\n");
    return 3;
  }
  if (!args.isSet(demoOpt)) {
    // Keep the monitor list current: monitors come and go, and the window can be moved.
    auto publishScreens = [&state, window] {
      QVector<AppState::ScreenInfo> list;
      const auto screens = QGuiApplication::screens();
      // Windows keeps each output's rate as a fraction; the window system gives a rounded figure.
      const std::vector<backhaul::DisplayRate> exact = backhaul::readDisplayRates();
      for (const QScreen* s : screens) {
        const int number = static_cast<int>(list.size()) + 1;
        // Some systems give no name; the position in the list is then the only handle.
        const QString key = s->name().isEmpty() ? QStringLiteral("monitor-%1").arg(number) : s->name();
        QString title = s->name().isEmpty() ? T("モニター%1").arg(number) : s->name();
        if (title.startsWith(QStringLiteral("\\\\.\\"))) title.remove(0, 4);  // "\\.\DISPLAY2" -> "DISPLAY2"
        if (!s->model().isEmpty() && s->model() != s->name()) title += QStringLiteral("（%1）").arg(s->model());
        const QSize pixels = s->size() * s->devicePixelRatio();
        backhaul::RefreshRate rate = backhaul::approximateRate(s->refreshRate());
        for (const backhaul::DisplayRate& d : exact) {
          if (!s->name().isEmpty() && QString::fromStdWString(d.name) == s->name()) {
            const backhaul::RefreshRate read = backhaul::exactRate(d.numerator, d.denominator);
            if (backhaul::known(read)) rate = read;
          }
        }
        const QString mode = QStringLiteral("%1×%2・%3Hz")
                                 .arg(pixels.width())
                                 .arg(pixels.height())
                                 .arg(QString::number(backhaul::known(rate) ? rate.hz : s->refreshRate(), 'g', 4));
        list.push_back({key, title, mode, rate});
      }
      const int own = window->screen() != nullptr ? static_cast<int>(screens.indexOf(window->screen())) : -1;
      state.setScreens(list, own >= 0 ? list[own].key : QString());
    };
    publishScreens();
    // Someone may change a monitor's rate in the Windows settings while the program runs.
    const auto watchRate = [window, publishScreens](QScreen* s) {
      QObject::connect(s, &QScreen::refreshRateChanged, window, publishScreens);
    };
    for (QScreen* s : QGuiApplication::screens()) watchRate(s);
    QObject::connect(&qtApp, &QGuiApplication::screenAdded, window, watchRate);
    QObject::connect(&qtApp, &QGuiApplication::screenAdded, window, publishScreens);
    QObject::connect(&qtApp, &QGuiApplication::screenRemoved, window, publishScreens);
    QObject::connect(window, &QWindow::screenChanged, window, publishScreens);
  }

  if (args.isSet(sizeOpt)) {
    const QStringList parts = args.value(sizeOpt).split(QLatin1Char('x'));
    bool okW = false, okH = false;
    const int w = parts.size() == 2 ? parts[0].toInt(&okW) : 0;
    const int h = parts.size() == 2 ? parts[1].toInt(&okH) : 0;
    if (!okW || !okH || w < 320 || h < 240 || w > 16384 || h > 16384) {
      std::fprintf(stderr, "--window-size wants <width>x<height>, for example 1280x720\n");
      return 5;
    }
    window->resize(w, h);
  }

  if (args.isSet(pageOpt)) {
    const QString page = args.value(pageOpt);
    if (page != QStringLiteral("slots") && page != QStringLiteral("audio") && page != QStringLiteral("video") &&
        page != QStringLiteral("zoom") && page != QStringLiteral("project") && page != QStringLiteral("return") &&
        page != QStringLiteral("software") && page != QStringLiteral("check") && page != QStringLiteral("osc") &&
        page != QStringLiteral("look")) {
      std::fprintf(stderr, "--settings wants check, zoom, slots, audio, video, return, project, osc, look or software\n");
      return 5;
    }
    window->setProperty("settingsTab", page);
    window->setProperty("settingsOpen", true);
  }

  if (args.isSet(recoverOpt)) window->setProperty("recoverSample", true);
  if (args.isSet(arrivalOpt)) window->setProperty("arrivalSample", true);
  if (args.isSet(lockOpt)) state.setLocked(true);
  if (args.isSet(textSizeOpt)) state.setTextSize(args.value(textSizeOpt));
  if (args.isSet(contrastOpt)) state.setHighContrast(true);
  if (args.isSet(touchOpt)) state.setTouchMode(true);
  if (args.isSet(tagsOpt)) state.flashTags();
  if (args.isSet(menuOpt)) {
    const QString which = args.value(menuOpt);
    if (which != QStringLiteral("file") && which != QStringLiteral("settings") && which != QStringLiteral("help")) {
      std::fprintf(stderr, "--menu wants file, settings or help\n");
      return 5;
    }
    // The top of the list is where the menu's title is: the same place the title puts it.
    QMetaObject::invokeMethod(window, "showMenuForPicture", Q_ARG(QVariant, which));
  }

  if (args.isSet(returnOpt)) {
    const QString send = args.value(returnOpt);
    if (send != QStringLiteral("on") && send != QStringLiteral("off")) {
      std::fprintf(stderr, "--return wants on or off\n");
      return 5;
    }
    state.setReturnInAll(send == QStringLiteral("on"));
    window->setProperty("returnPicked", true);
  }

  // Starting again after a crash. Not for the demo or for pictures; the mark is set once
  // the window is up, so that a program that cannot even start is not started for ever.
  if (!demo && !args.isSet(shotOpt)) {
    const QString folder = QDir::toNativeSeparators(QFileInfo(SettingsSaver::defaultPath()).absolutePath());
    QTimer::singleShot(0, &qtApp, [folder] { watchdog::begin(folder.toStdString()); });
    QObject::connect(&qtApp, &QCoreApplication::aboutToQuit, &qtApp, [] { watchdog::end(); });
    if (args.isSet(resumeOpt)) {
      // The devices get a moment to start before the meeting is joined again.
      QTimer::singleShot(2000, &meeting, [&meeting, &state, &showLog] {
        showLog.note(backhaul::LogKind::Restarted);
        if (meeting.resume()) {
          state.notice_ = T("前回は異常終了しました。入っていた会議に入り直しています");
          state.notifyChanged();
          QTimer::singleShot(20000, &state, [&state] {
            if (state.notice_ == T("前回は異常終了しました。入っていた会議に入り直しています")) {
              state.notice_.clear();
              state.notifyChanged();
            }
          });
        }
      });
    } else {
      meeting.forgetResume();
    }
  }

  if (args.isSet(shotOpt)) {
    const QString path = args.value(shotOpt);
    // Give the scene a moment to lay out and paint before grabbing it.
    QTimer::singleShot(800, window, [window, path] {
      const QImage image = window->grabWindow();
      if (image.isNull() || !image.save(path)) {
        std::fprintf(stderr, "screenshot: could not save %s\n", qPrintable(path));
        QCoreApplication::exit(4);
        return;
      }
      QCoreApplication::exit(0);
    });
  }
  return qtApp.exec();
}
