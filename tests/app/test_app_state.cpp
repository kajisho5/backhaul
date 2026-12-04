#include <QEventLoop>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTimer>

#include "app_state.h"
#include "check.h"
#include "demo_source.h"
#include "dictionary_translator.h"
#include "settings_saver.h"

namespace {

QVariant slotData(AppState& app, int row, int role) { return app.slotList()->data(app.slotList()->index(row), role); }
QVariant personData(AppState& app, int row, int role) {
  return app.participants()->data(app.participants()->index(row), role);
}

}  // namespace

int main(int argc, char* argv[]) {
  QGuiApplication qtApp(argc, argv);

  {  // an empty app is a valid state: nothing connected, no rows, nothing crashes
    AppState app;
    CHECK(app.slotList()->rowCount() == 0);
    CHECK(app.participantCount() == 0);
    app.nudgeGain(0, 1);
    app.nudgeDelay(3, -1);
    app.setFreezeOnLoss(-1, true);
    app.assignToSelected(0);
    app.setSelected(5);
    CHECK(app.selected() == 0);
    CHECK(!app.sansFamily().isEmpty() && !app.monoFamily().isEmpty());
  }

  AppState app;
  loadDemo(app);
  CHECK(app.slotList()->rowCount() == 5);
  CHECK(app.participantCount() == 8);

  // The screen states come from the core decision logic.
  CHECK(slotData(app, 0, SlotModel::StateRole).toString() == "ok");
  CHECK(slotData(app, 1, SlotModel::StateRole).toString() == "camoff");
  CHECK(slotData(app, 1, SlotModel::VideoOutRole).toString() == "card");
  CHECK(slotData(app, 2, SlotModel::StateRole).toString() == "mute");
  CHECK(slotData(app, 2, SlotModel::LevelRole).toDouble() == 0.0);  // muted: meter must not move
  CHECK(slotData(app, 3, SlotModel::StateRole).toString() == "unstable");
  CHECK(slotData(app, 4, SlotModel::IsShareRole).toBool());

  // The top bar's counts: camera off and muting are not counted, only stopped and unsteady.
  CHECK(app.slotList()->stoppedCount() == 0);
  CHECK(app.slotList()->unsteadyCount() == 1);
  {
    int told = 0;
    const auto link = QObject::connect(app.slotList(), &SlotModel::countsChanged, [&told] { ++told; });
    app.slotList()->update(0, [](SlotRow& r) { r.situation.connected = false; });
    CHECK(told == 1);
    CHECK(app.slotList()->stoppedCount() == 1);
    CHECK(slotData(app, 0, SlotModel::StateRole).toString() == "lost");
    // Over some rows only (a single-output role): only the rows given are counted, each once,
    // and rows that are not there are left out.
    CHECK(app.slotList()->stoppedAmong({0}) == 1);
    CHECK(app.slotList()->stoppedAmong({1, 2}) == 0);
    CHECK(app.slotList()->stoppedAmong({0, 0, 99, -1}) == 1);
    CHECK(app.slotList()->unsteadyAmong({3}) == 1);
    CHECK(app.slotList()->unsteadyAmong({0, 4}) == 0);
    CHECK(app.slotList()->stoppedAmong({}) == 0);
    app.slotList()->update(0, [](SlotRow& r) { r.situation.connected = true; });
    CHECK(app.slotList()->stoppedCount() == 0);
    CHECK(app.slotList()->stoppedAmong({0}) == 0);
    QObject::disconnect(link);
  }
  CHECK(slotData(app, 4, SlotModel::DetailTextRole).toString() == QStringLiteral("16:9に切り取り"));

  // Tile placement: people fill the two left columns, the slide sits top right,
  // and the return tile goes right below it.
  CHECK(slotData(app, 0, SlotModel::GridRowRole).toInt() == 0 && slotData(app, 0, SlotModel::GridColumnRole).toInt() == 0);
  CHECK(slotData(app, 1, SlotModel::GridRowRole).toInt() == 0 && slotData(app, 1, SlotModel::GridColumnRole).toInt() == 1);
  CHECK(slotData(app, 2, SlotModel::GridRowRole).toInt() == 1 && slotData(app, 2, SlotModel::GridColumnRole).toInt() == 0);
  CHECK(slotData(app, 3, SlotModel::GridRowRole).toInt() == 1 && slotData(app, 3, SlotModel::GridColumnRole).toInt() == 1);
  CHECK(slotData(app, 4, SlotModel::GridRowRole).toInt() == 0 && slotData(app, 4, SlotModel::GridColumnRole).toInt() == 2);
  CHECK(app.returnRow() == 1);

  // Level: 0.5 dB steps, limited to -60..+12 dB.
  app.nudgeGain(0, 1);
  CHECK_NEAR(slotData(app, 0, SlotModel::GainRole).toDouble(), 0.5, 1e-9);
  app.nudgeGain(0, 1000);
  CHECK_NEAR(slotData(app, 0, SlotModel::GainRole).toDouble(), 12.0, 1e-9);
  app.nudgeGain(0, -1000);
  CHECK_NEAR(slotData(app, 0, SlotModel::GainRole).toDouble(), -60.0, 1e-9);

  // Delay: 10 ms steps, limited to 0..2000 ms.
  app.nudgeDelay(0, -1000);
  CHECK(slotData(app, 0, SlotModel::DelayRole).toInt() == 0);
  app.nudgeDelay(0, 3);
  CHECK(slotData(app, 0, SlotModel::DelayRole).toInt() == 30);
  app.nudgeDelay(0, 1000);
  CHECK(slotData(app, 0, SlotModel::DelayRole).toInt() == 2000);

  // Line-drop behaviour switch.
  app.setFreezeOnLoss(0, false);
  CHECK(!slotData(app, 0, SlotModel::FreezeOnLossRole).toBool());
  app.setFreezeOnLoss(0, true);
  CHECK(slotData(app, 0, SlotModel::FreezeOnLossRole).toBool());

  // Selection ignores rows that do not exist.
  app.setSelected(3);
  CHECK(app.selected() == 3);
  app.setSelected(99);
  CHECK(app.selected() == 3);
  app.setSelected(-1);
  CHECK(app.selected() == 3);

  // Assigning a waiting participant to the selected slot replaces the previous person.
  app.setSelected(0);
  CHECK(personData(app, 4, ParticipantModel::CanAssignRole).toBool());   // waiting
  CHECK(!personData(app, 5, ParticipantModel::CanAssignRole).toBool());  // host PC is never offered
  CHECK(!personData(app, 7, ParticipantModel::CanAssignRole).toBool());  // nor this app itself
  app.assignToSelected(4);
  CHECK(slotData(app, 0, SlotModel::ZoomNameRole).toString() == personData(app, 4, ParticipantModel::NameRole).toString());
  CHECK(personData(app, 4, ParticipantModel::TagRole).toString() == QStringLiteral("枠1"));
  CHECK(personData(app, 0, ParticipantModel::CanAssignRole).toBool());  // the previous person is free again
  // The newcomer shows a name card and is silent until picture and sound actually arrive.
  CHECK(slotData(app, 0, SlotModel::VideoOutRole).toString() == "card");
  CHECK(slotData(app, 0, SlotModel::LevelRole).toDouble() == 0.0);
  app.assignToSelected(99);  // bad row: ignored
  CHECK(personData(app, 4, ParticipantModel::TagRole).toString() == QStringLiteral("枠1"));

  {  // settings screen: routes, names, adding a slot
    AppState a;
    loadDemo(a);
    int edits = 0;
    QObject::connect(&a, &AppState::settingsEdited, [&edits] { ++edits; });

    CHECK(slotData(a, 0, SlotModel::ChannelTextRole).toString() == QStringLiteral("ch 1"));
    a.toggleRoute(0, 3);
    CHECK(slotData(a, 0, SlotModel::ChannelsRole).toInt() == 0b101);
    CHECK(slotData(a, 0, SlotModel::ChannelTextRole).toString() == QStringLiteral("ch 1・3"));
    a.toggleRoute(0, 1);
    a.toggleRoute(0, 3);
    CHECK(slotData(a, 0, SlotModel::ChannelTextRole).toString().isEmpty());
    CHECK(edits == 3);
    a.toggleRoute(0, 0);   // outside the device's channels: ignored
    a.toggleRoute(0, 9);
    a.toggleRoute(99, 1);
    CHECK(edits == 3);

    a.setLabel(1, QStringLiteral("見本 花子（司会）"));
    CHECK(slotData(a, 1, SlotModel::LabelRole).toString() == QStringLiteral("見本 花子（司会）"));
    a.setLabel(1, QString(100, QLatin1Char('x')));
    CHECK(slotData(a, 1, SlotModel::LabelRole).toString().size() == AppState::kMaxLabelLength);
    a.setZoomName(1, QStringLiteral("Mihon H."));
    CHECK(slotData(a, 1, SlotModel::ZoomNameRole).toString() == QStringLiteral("Mihon H."));
    const int before = edits;
    a.setZoomName(1, QStringLiteral("Mihon H."));  // no change, no save
    CHECK(edits == before);

    CHECK(a.cropSlides());
    a.setCropSlides(false);
    CHECK(!a.cropSlides());
    CHECK(slotData(a, 4, SlotModel::DetailTextRole).toString() == QStringLiteral("全体を表示"));

    // A new person goes after the last person; the slide and the people in it keep their place.
    a.addPersonSlot();
    CHECK(a.slotList()->rowCount() == 6);
    CHECK(slotData(a, 4, SlotModel::NumberRole).toString() == QStringLiteral("5"));
    CHECK(!slotData(a, 4, SlotModel::IsShareRole).toBool());
    CHECK(slotData(a, 4, SlotModel::StateRole).toString() == QStringLiteral("unassigned"));
    CHECK(slotData(a, 5, SlotModel::IsShareRole).toBool());
    CHECK(a.selected() == 4);
    CHECK(personData(a, 3, ParticipantModel::TagRole).toString() == QStringLiteral("枠4"));
    for (int i = 0; i < 40; ++i) a.addPersonSlot();
    CHECK(a.slotList()->rowCount() == AppState::kMaxPersonSlots + 1);
    CHECK(!a.canAddSlot());
  }

  {  // moving a slot: numbers, selection, monitors and people follow; slides stay at the end
    AppState a;
    a.loadDefaults();
    a.setRole(QStringLiteral("all"));
    for (int i = 0; i < 4; ++i) a.setLabel(i, QStringLiteral("架空%1").arg(i + 1));
    CHECK(a.slotList()->rowCount() == 5);
    a.setSelected(1);
    a.moveSlot(1, 3);
    CHECK(slotData(a, 0, SlotModel::LabelRole).toString() == QStringLiteral("架空1"));
    CHECK(slotData(a, 1, SlotModel::LabelRole).toString() == QStringLiteral("架空3"));
    CHECK(slotData(a, 2, SlotModel::LabelRole).toString() == QStringLiteral("架空4"));
    CHECK(slotData(a, 3, SlotModel::LabelRole).toString() == QStringLiteral("架空2"));
    for (int i = 0; i < 4; ++i) CHECK(slotData(a, i, SlotModel::NumberRole).toString() == QString::number(i + 1));
    CHECK(slotData(a, 4, SlotModel::NumberRole).toString() == QStringLiteral("S"));
    CHECK(a.selected() == 3);
    // dropped past the last person (onto the slide): it goes to the end of the people
    a.moveSlot(0, 4);
    CHECK(slotData(a, 3, SlotModel::LabelRole).toString() == QStringLiteral("架空1"));
    CHECK(slotData(a, 4, SlotModel::IsShareRole).toBool());
    CHECK(a.selected() == 2);
    // a slide is not moved, a bad place does nothing
    a.moveSlot(4, 0);
    a.moveSlot(-1, 0);
    a.moveSlot(0, 0);
    CHECK(slotData(a, 4, SlotModel::IsShareRole).toBool());
    CHECK(slotData(a, 0, SlotModel::LabelRole).toString() == QStringLiteral("架空3"));
    // the order is what is saved
    AppState b;
    CHECK(b.applySettings(a.settingsJson()));
    CHECK(slotData(b, 0, SlotModel::LabelRole).toString() == QStringLiteral("架空3"));
    CHECK(slotData(b, 3, SlotModel::LabelRole).toString() == QStringLiteral("架空1"));
  }

  {  // what is saved comes back the same
    AppState a;
    a.loadDefaults();
    CHECK(a.slotList()->rowCount() == 5);
    CHECK(slotData(a, 0, SlotModel::StateRole).toString() == QStringLiteral("unassigned"));
    a.setLabel(0, QStringLiteral("架空 一郎"));
    a.setZoomName(0, QStringLiteral("Kakuu Ichiro"));
    a.nudgeGain(0, 3);
    a.nudgeDelay(0, 12);
    a.setFreezeOnLoss(0, true);
    a.toggleRoute(0, 6);
    a.setAudioAsio(false);
    a.setCropSlides(false);
    a.addPersonSlot();

    // The show lock is for this run only: it is never written to the settings.
    {
      const QJsonObject before = a.settingsJson();
      CHECK(!a.locked());
      a.setLocked(true);
      CHECK(a.locked() && a.settingsJson() == before);
      AppState fresh;
      CHECK(fresh.applySettings(a.settingsJson()) && !fresh.locked());
      a.setLocked(false);
    }
    // Coming back after a dropped line: on unless switched off, and kept with the Zoom settings.
    CHECK(a.rejoins() && !a.settingsJson().value(QStringLiteral("zoom")).toObject().contains(QStringLiteral("rejoin")));
    a.setRejoins(false);
    CHECK(a.settingsJson().value(QStringLiteral("zoom")).toObject().value(QStringLiteral("rejoin")).isBool());
    {
      AppState off;
      CHECK(off.applySettings(a.settingsJson()) && !off.rejoins());
      QJsonObject wrong = a.settingsJson();
      QJsonObject zoom = wrong.value(QStringLiteral("zoom")).toObject();
      zoom[QStringLiteral("rejoin")] = QStringLiteral("yes");
      wrong[QStringLiteral("zoom")] = zoom;
      AppState refuses;
      refuses.loadDefaults();
      CHECK(!refuses.applySettings(wrong) && refuses.rejoins());
    }
    a.setRejoins(true);
    // The notice for someone coming into a slot: off unless switched on, and written only when on.
    CHECK(!a.tellsArrivals() && !a.settingsJson().contains(QStringLiteral("tellsArrivals")));
    a.setTellsArrivals(true);
    CHECK(a.settingsJson().value(QStringLiteral("tellsArrivals")).toBool());
    {
      AppState on;
      CHECK(on.applySettings(a.settingsJson()) && on.tellsArrivals());
      QJsonObject wrong = a.settingsJson();
      wrong[QStringLiteral("tellsArrivals")] = QStringLiteral("yes");
      AppState refuses;
      refuses.loadDefaults();
      CHECK(!refuses.applySettings(wrong) && !refuses.tellsArrivals());
    }
    a.setTellsArrivals(false);
    {
      AppState old;  // a file written before the setting existed: off
      CHECK(old.applySettings(a.settingsJson()) && !old.tellsArrivals());
    }
    // The protection of the outputs: on unless switched off; older files without it mean on.
    CHECK(a.limitOutputs());
    a.setLimitOutputs(false);
    {
      AppState off;
      CHECK(off.applySettings(a.settingsJson()) && !off.limitOutputs());
      QJsonObject old = a.settingsJson();
      QJsonObject audio = old.value(QStringLiteral("audio")).toObject();
      audio.remove(QStringLiteral("limit"));
      old[QStringLiteral("audio")] = audio;
      CHECK(off.applySettings(old) && off.limitOutputs());
      audio[QStringLiteral("limit")] = 1;
      old[QStringLiteral("audio")] = audio;
      CHECK(!off.applySettings(old));
    }
    a.setLimitOutputs(true);
    // The all-mix channel: not sent at first (and not written), kept over a restart, older files
    // mean not sent, wrong values are refused, the warning names slots that share the channel.
    CHECK(a.allMixChannel() == 0 && a.allMixWarning().isEmpty());
    CHECK(!a.settingsJson().value(QStringLiteral("audio")).toObject().contains(QStringLiteral("allMix")));
    a.setAllMixChannel(33);
    a.setAllMixChannel(-1);
    CHECK(a.allMixChannel() == 0);
    a.setAllMixChannel(8);
    CHECK(a.allMixChannel() == 8 && a.allMixWarning().isEmpty());  // free channel
    a.setAllMixChannel(1);
    CHECK(!a.allMixWarning().isEmpty());  // slot 1 sends to ch 1 by default
    {
      AppState b;
      CHECK(b.applySettings(a.settingsJson()) && b.allMixChannel() == 1);
      QJsonObject file = a.settingsJson();
      QJsonObject audio = file.value(QStringLiteral("audio")).toObject();
      audio.remove(QStringLiteral("allMix"));
      file[QStringLiteral("audio")] = audio;
      CHECK(b.applySettings(file) && b.allMixChannel() == 0);
      for (const QJsonValue& bad : {QJsonValue(0), QJsonValue(33), QJsonValue(1.5), QJsonValue(QStringLiteral("1"))}) {
        audio[QStringLiteral("allMix")] = bad;
        file[QStringLiteral("audio")] = audio;
        CHECK(!b.applySettings(file));
      }
    }
    a.setAllMixChannel(0);
    // The recording folder: not chosen at first, kept over a restart, never a wrong type.
    CHECK(a.recordFolder().isEmpty());
    CHECK(!a.settingsJson().value(QStringLiteral("audio")).toObject().contains(QStringLiteral("recordFolder")));
    a.setRecordFolder(QStringLiteral("D:/recordings-otter"));
    {
      AppState again;
      CHECK(again.applySettings(a.settingsJson()) && again.recordFolder() == QStringLiteral("D:/recordings-otter"));
      QJsonObject wrong = a.settingsJson();
      QJsonObject audio = wrong.value(QStringLiteral("audio")).toObject();
      audio[QStringLiteral("recordFolder")] = 7;
      wrong[QStringLiteral("audio")] = audio;
      CHECK(!again.applySettings(wrong));
      again.loadDefaults();
      CHECK(again.recordFolder().isEmpty());
    }
    a.setRecordFolder(QString());
    // A slot held by the operator stays held over a restart; older files have no such field.
    a.setHeld(0, true);
    {
      AppState again;
      CHECK(again.applySettings(a.settingsJson()) && again.slotList()->rows()[0].held && !again.slotList()->rows()[1].held);
      QJsonObject wrong = a.settingsJson();
      QJsonArray slotArray = wrong.value(QStringLiteral("slots")).toArray();
      QJsonObject first = slotArray[0].toObject();
      first[QStringLiteral("held")] = QStringLiteral("yes");
      slotArray[0] = first;
      wrong[QStringLiteral("slots")] = slotArray;
      CHECK(!again.applySettings(wrong));
    }
    a.setHeld(0, false);
    // Turning a slot's picture: as it comes unless set, written only when turned (so older files
    // load as before), kept over a restart, bad values refused, locked or not alike.
    {
      CHECK(a.slotList()->rows()[0].rotation == backhaul::Rotation::None);
      CHECK(!a.settingsJson().value(QStringLiteral("slots")).toArray()[0].toObject().contains(QStringLiteral("rotation")));
      a.setRotation(0, 1);
      a.setRotation(1, 2);
      a.setRotation(0, 7);   // not a choice: nothing changes
      a.setRotation(-1, 1);  // a row that does not exist
      a.setRotation(5000, 1);
      CHECK(a.slotList()->rows()[0].rotation == backhaul::Rotation::Right90);
      AppState again;
      CHECK(again.applySettings(a.settingsJson()));
      CHECK(again.slotList()->rows()[0].rotation == backhaul::Rotation::Right90);
      CHECK(again.slotList()->rows()[1].rotation == backhaul::Rotation::Left90);
      CHECK(again.slotList()->data(again.slotList()->index(1), SlotModel::RotationRole).toInt() == 2);
      a.setLocked(true);
      a.setRotation(0, 2);
      CHECK(a.slotList()->rows()[0].rotation == backhaul::Rotation::Left90);
      a.setLocked(false);
      for (const QJsonValue& bad : {QJsonValue(QStringLiteral("up")), QJsonValue(1)}) {
        QJsonObject wrong = a.settingsJson();
        QJsonArray slotArray = wrong.value(QStringLiteral("slots")).toArray();
        QJsonObject first = slotArray[0].toObject();
        first[QStringLiteral("rotation")] = bad;
        slotArray[0] = first;
        wrong[QStringLiteral("slots")] = slotArray;
        AppState refuses;
        CHECK(!refuses.applySettings(wrong));
      }
      a.setRotation(0, 0);
      a.setRotation(1, 0);
    }
    // The stand-in image for a dropped line: the name card or a held picture unless one is chosen;
    // written only when used (older files load as before); a missing or unreadable file is said and
    // never shown; asking for it without a usable image changes nothing; a slide never takes one.
    {
      QTemporaryDir dir;
      CHECK(dir.isValid());
      const QString good = dir.filePath(QStringLiteral("sample_wait.png"));
      QImage picture(64, 36, QImage::Format_RGB32);
      picture.fill(Qt::blue);
      CHECK(picture.save(good));
      const QString notPicture = dir.filePath(QStringLiteral("sample_note.png"));
      QFile text(notPicture);
      CHECK(text.open(QIODevice::WriteOnly) && text.write("not a picture") > 0);
      text.close();
      const QModelIndex first = a.slotList()->index(0);
      CHECK(a.slotList()->data(first, SlotModel::LossPolicyRole).toInt() == 0);
      CHECK(!a.slotList()->data(first, SlotModel::LossImageSetRole).toBool());
      const QJsonObject plain = a.settingsJson().value(QStringLiteral("slots")).toArray()[0].toObject();
      CHECK(!plain.contains(QStringLiteral("lossImage")) && !plain.contains(QStringLiteral("onLoss")));
      QStringList asked;
      QString answer;  // what the stand-in "window" returns; empty = cancelled
      a.setImagePicker([&asked, &answer] { asked << QStringLiteral("asked"); return answer; });
      a.setLossPolicy(0, 2);  // no image yet and the window is cancelled: stays as it was
      CHECK(asked.size() == 1);
      CHECK(a.slotList()->data(first, SlotModel::LossPolicyRole).toInt() == 0);
      answer = good;  // the window is answered with a real picture: policy and picture are set together
      a.setLossPolicy(0, 2);
      CHECK(asked.size() == 2);
      CHECK(a.slotList()->data(first, SlotModel::LossPolicyRole).toInt() == 2);
      CHECK(a.slotList()->data(first, SlotModel::LossImageNameRole).toString() == QStringLiteral("sample_wait.png"));
      a.removeLossImage(0);  // back to the start for the cases below
      CHECK(a.slotList()->data(first, SlotModel::LossPolicyRole).toInt() == 1);
      a.setLossPolicy(0, 0);
      answer.clear();
      a.setLossImage(0, notPicture);  // chosen but not a picture: said, never used
      CHECK(a.slotList()->data(first, SlotModel::LossImageProblemRole).toBool());
      CHECK(a.slotList()->data(first, SlotModel::LossImageUrlRole).toString().isEmpty());
      a.setLossPolicy(0, 2);
      CHECK(a.slotList()->data(first, SlotModel::LossPolicyRole).toInt() == 0);
      a.setLossImage(0, good);
      CHECK(a.slotList()->data(first, SlotModel::LossImageNameRole).toString() == QStringLiteral("sample_wait.png"));
      CHECK(!a.slotList()->data(first, SlotModel::LossImageProblemRole).toBool());
      CHECK(a.slotList()->data(first, SlotModel::LossImageLineRole).toString().contains(QStringLiteral("64×36")));
      CHECK(a.slotList()->data(first, SlotModel::LossImageUrlRole).toString().startsWith(QStringLiteral("file:")));
      a.setLossPolicy(0, 2);
      CHECK(a.slotList()->data(first, SlotModel::LossPolicyRole).toInt() == 2);
      CHECK(a.slotList()->rows()[0].situation.imageUsable);
      CHECK(a.slotList()->data(first, SlotModel::LossPolicyRole).toInt() == 2 && !a.slotList()->data(first, SlotModel::FreezeOnLossRole).toBool());
      a.setLossPolicy(0, 9);  // not a choice
      a.setLossPolicy(5000, 2);
      CHECK(a.slotList()->data(first, SlotModel::LossPolicyRole).toInt() == 2);
      int chosen = 0, missing = 0;
      a.lossImageCounts(&chosen, &missing);
      CHECK(chosen == 1 && missing == 0);
      {  // kept over a restart
        AppState again;
        CHECK(again.applySettings(a.settingsJson()));
        CHECK(again.slotList()->rows()[0].situation.onDisconnect == backhaul::DisconnectPolicy::Image);
        CHECK(again.slotList()->rows()[0].lossImage == good && again.slotList()->rows()[0].situation.imageUsable);
      }
      {  // the file went away: kept as chosen, but said, and the name card shows meanwhile
        AppState moved;
        QJsonObject settings = a.settingsJson();
        QJsonArray slotArray = settings.value(QStringLiteral("slots")).toArray();
        QJsonObject firstSlot = slotArray[0].toObject();
        firstSlot[QStringLiteral("lossImage")] = dir.filePath(QStringLiteral("gone.png"));
        slotArray[0] = firstSlot;
        settings[QStringLiteral("slots")] = slotArray;
        CHECK(moved.applySettings(settings));
        CHECK(moved.slotList()->rows()[0].situation.onDisconnect == backhaul::DisconnectPolicy::Image);
        CHECK(!moved.slotList()->rows()[0].situation.imageUsable);
        CHECK(moved.slotList()->data(moved.slotList()->index(0), SlotModel::LossImageProblemRole).toBool());
        moved.lossImageCounts(&chosen, &missing);
        CHECK(chosen == 1 && missing == 1);
      }
      for (const QJsonValue& bad : {QJsonValue(5), QJsonValue(QString(2000, QLatin1Char('x')))}) {  // wrong kinds of value
        QJsonObject wrong = a.settingsJson();
        QJsonArray slotArray = wrong.value(QStringLiteral("slots")).toArray();
        QJsonObject firstSlot = slotArray[0].toObject();
        firstSlot[QStringLiteral("lossImage")] = bad;
        slotArray[0] = firstSlot;
        wrong[QStringLiteral("slots")] = slotArray;
        AppState refuses;
        CHECK(!refuses.applySettings(wrong));
      }
      {  // "image" without an image, or anything else, is refused
        for (const QString& value : {QStringLiteral("card"), QStringLiteral("image")}) {
          QJsonObject wrong = a.settingsJson();
          QJsonArray slotArray = wrong.value(QStringLiteral("slots")).toArray();
          QJsonObject firstSlot = slotArray[0].toObject();
          firstSlot[QStringLiteral("onLoss")] = value;
          if (value == QStringLiteral("image")) firstSlot.remove(QStringLiteral("lossImage"));
          slotArray[0] = firstSlot;
          wrong[QStringLiteral("slots")] = slotArray;
          AppState refuses;
          CHECK(!refuses.applySettings(wrong));
        }
      }
      a.setLocked(true);  // taking it off asks the operator in the settings window, not mid-show
      a.removeLossImage(0);
      CHECK(a.slotList()->rows()[0].lossImage == good);
      a.setLocked(false);
      a.removeLossImage(0);
      CHECK(a.slotList()->rows()[0].lossImage.isEmpty());
      CHECK(a.slotList()->rows()[0].situation.onDisconnect == backhaul::DisconnectPolicy::NameCard);
      CHECK(!a.settingsJson().value(QStringLiteral("slots")).toArray()[0].toObject().contains(QStringLiteral("onLoss")));
      a.setLossPolicy(0, 0);
      CHECK(a.slotList()->rows()[0].situation.onDisconnect == backhaul::DisconnectPolicy::Freeze);
      int shareRow = -1;
      for (int i = 0; i < a.slotList()->rows().size(); ++i)
        if (a.slotList()->rows()[i].situation.kind == backhaul::SlotKind::Share) shareRow = i;
      if (shareRow >= 0) {
        a.setLossImage(shareRow, good);
        a.setLossPolicy(shareRow, 2);  // a slide has no stand-in image
        CHECK(a.slotList()->rows()[shareRow].situation.onDisconnect != backhaul::DisconnectPolicy::Image);
        a.removeLossImage(shareRow);
      }
    }
    // The arrow for the sharer's pointer: off unless chosen; kept over a restart; written only
    // when on (older files read as off); a wrong value, or one on a person slot, is refused.
    {
      CHECK(!a.shareCursor());
      for (const QJsonValue& s : a.settingsJson().value(QStringLiteral("slots")).toArray())
        CHECK(!s.toObject().contains(QStringLiteral("cursorArrow")));
      a.setShareCursor(true);
      CHECK(a.shareCursor());
      AppState again;
      CHECK(again.applySettings(a.settingsJson()));
      CHECK(again.shareCursor());
      a.setLocked(true);
      a.setShareCursor(false);  // not while locked
      CHECK(a.shareCursor());
      a.setLocked(false);
      a.setShareCursor(false);
      CHECK(!a.shareCursor());
      int shareRow = -1;
      for (int i = 0; i < a.slotList()->rows().size(); ++i)
        if (a.slotList()->rows()[i].situation.kind == backhaul::SlotKind::Share) shareRow = i;
      CHECK(shareRow >= 0);
      auto withArrow = [&a](int at, const QJsonValue& value) {
        QJsonObject changed = a.settingsJson();
        QJsonArray slotArray = changed.value(QStringLiteral("slots")).toArray();
        QJsonObject one = slotArray[at].toObject();
        one[QStringLiteral("cursorArrow")] = value;
        slotArray[at] = one;
        changed[QStringLiteral("slots")] = slotArray;
        return changed;
      };
      if (shareRow >= 0) {
        AppState off;
        CHECK(off.applySettings(withArrow(shareRow, false)) && !off.shareCursor());
        for (const QJsonValue& wrong : {QJsonValue(1), QJsonValue(QStringLiteral("true"))}) {
          AppState refuses;
          CHECK(!refuses.applySettings(withArrow(shareRow, wrong)));
        }
      }
      AppState refuses;
      CHECK(!refuses.applySettings(withArrow(0, true)));  // a person has no pointer to show
    }
    // Picture delay: none unless set, ten milliseconds a step up to 500, people only; kept over a
    // restart, written only when set, and an out-of-range value in a file is refused.
    {
      CHECK(a.slotList()->rows()[0].videoDelayMs == 0);
      const QJsonObject plain = a.settingsJson().value(QStringLiteral("slots")).toArray()[0].toObject();
      CHECK(!plain.contains(QStringLiteral("videoDelayMs")));
      a.nudgeVideoDelay(0, 3);
      CHECK(a.slotList()->rows()[0].videoDelayMs == 30);
      CHECK(slotData(a, 0, SlotModel::VideoDelayRole).toInt() == 30);
      a.nudgeVideoDelay(0, 1000);
      CHECK(a.slotList()->rows()[0].videoDelayMs == 500);
      a.nudgeVideoDelay(0, -1000);
      CHECK(a.slotList()->rows()[0].videoDelayMs == 0);
      a.nudgeVideoDelay(0, 12);
      AppState again;
      CHECK(again.applySettings(a.settingsJson()));
      CHECK(again.slotList()->rows()[0].videoDelayMs == 120 && again.slotList()->rows()[1].videoDelayMs == 0);
      a.nudgeVideoDelay(5000, 1);  // a row that does not exist is ignored
      a.nudgeVideoDelay(-1, 1);
      for (const QJsonValue& wrong : {QJsonValue(-10), QJsonValue(510), QJsonValue(QStringLiteral("120")), QJsonValue(true)}) {
        QJsonObject changed = a.settingsJson();
        QJsonArray slotArray = changed.value(QStringLiteral("slots")).toArray();
        QJsonObject first = slotArray[0].toObject();
        first[QStringLiteral("videoDelayMs")] = wrong;
        slotArray[0] = first;
        changed[QStringLiteral("slots")] = slotArray;
        AppState refuses;
        CHECK(!refuses.applySettings(changed));
      }
      int shareRow = -1;
      for (int i = 0; i < a.slotList()->rows().size(); ++i)
        if (a.slotList()->rows()[i].situation.kind == backhaul::SlotKind::Share) shareRow = i;
      if (shareRow >= 0) {
        a.nudgeVideoDelay(shareRow, 5);  // a slide takes none
        CHECK(a.slotList()->rows()[shareRow].videoDelayMs == 0);
        QJsonObject changed = a.settingsJson();
        QJsonArray slotArray = changed.value(QStringLiteral("slots")).toArray();
        QJsonObject slide = slotArray[shareRow].toObject();
        slide[QStringLiteral("videoDelayMs")] = 100;
        slotArray[shareRow] = slide;
        changed[QStringLiteral("slots")] = slotArray;
        AppState refuses;
        CHECK(!refuses.applySettings(changed));
      }
      a.nudgeVideoDelay(0, -1000);
    }
    // Automatic level: off and -20 dBFS unless set; kept over a restart; written only when set,
    // so a file from before this existed (no such fields) loads as off.
    {
      CHECK(!a.slotList()->rows()[0].autoLevel && a.slotList()->rows()[0].autoTargetDb == -20);
      const QJsonObject plain = a.settingsJson().value(QStringLiteral("slots")).toArray()[0].toObject();
      CHECK(!plain.contains(QStringLiteral("autoLevel")) && !plain.contains(QStringLiteral("autoTargetDb")));
      AppState older;
      CHECK(older.applySettings(a.settingsJson()) && !older.slotList()->rows()[0].autoLevel && older.slotList()->rows()[0].autoTargetDb == -20);
      a.setAutoLevel(0, true);
      for (int i = 0; i < 3; ++i) a.nudgeAutoTarget(0, 1);
      AppState again;
      CHECK(again.applySettings(a.settingsJson()));
      CHECK(again.slotList()->rows()[0].autoLevel && again.slotList()->rows()[0].autoTargetDb == -17);
      CHECK(!again.slotList()->rows()[1].autoLevel);
      a.nudgeAutoTarget(0, 100);
      CHECK(a.slotList()->rows()[0].autoTargetDb == -10);
      a.nudgeAutoTarget(0, -100);
      CHECK(a.slotList()->rows()[0].autoTargetDb == -30);
      a.setAutoLevel(5000, true);  // a row that does not exist is ignored
      a.setAutoLevel(-1, true);
      auto withField = [&a](const QString& key, const QJsonValue& value) {
        QJsonObject changed = a.settingsJson();
        QJsonArray slotArray = changed.value(QStringLiteral("slots")).toArray();
        QJsonObject first = slotArray[0].toObject();
        first[key] = value;
        slotArray[0] = first;
        changed[QStringLiteral("slots")] = slotArray;
        return changed;
      };
      AppState bad;
      CHECK(!bad.applySettings(withField(QStringLiteral("autoLevel"), QStringLiteral("yes"))));
      CHECK(!bad.applySettings(withField(QStringLiteral("autoTargetDb"), 5)));
      CHECK(!bad.applySettings(withField(QStringLiteral("autoTargetDb"), -99)));
      CHECK(!bad.applySettings(withField(QStringLiteral("autoTargetDb"), QStringLiteral("loud"))));
      a.setAutoLevel(0, false);
      a.nudgeAutoTarget(0, 20);
      CHECK(a.slotList()->rows()[0].autoTargetDb == -10);
      a.nudgeAutoTarget(0, -10);
    }
    // Picture brightness and contrast: standard unless moved, a few percent a step, kept in a narrow
    // range, written only when moved so a file from before this loads as standard.
    {
      CHECK(a.slotList()->rows()[0].colour.brightnessPct == 0 && a.slotList()->rows()[0].colour.contrastPct == 100);
      const QJsonObject plain = a.settingsJson().value(QStringLiteral("slots")).toArray()[0].toObject();
      CHECK(!plain.contains(QStringLiteral("brightnessPct")) && !plain.contains(QStringLiteral("contrastPct")));
      a.nudgeBrightness(0, 3);
      a.nudgeContrast(0, -2);
      CHECK(a.slotList()->rows()[0].colour.brightnessPct == 6 && a.slotList()->rows()[0].colour.contrastPct == 96);
      CHECK(a.slotList()->rows()[1].colour.brightnessPct == 0 && a.slotList()->rows()[1].colour.contrastPct == 100);
      AppState again;
      CHECK(again.applySettings(a.settingsJson()));
      CHECK(again.slotList()->rows()[0].colour.brightnessPct == 6 && again.slotList()->rows()[0].colour.contrastPct == 96);
      CHECK(again.slotList()->rows()[1].colour.brightnessPct == 0 && again.slotList()->rows()[1].colour.contrastPct == 100);
      a.nudgeBrightness(0, 1000);
      a.nudgeContrast(0, 1000);
      CHECK(a.slotList()->rows()[0].colour.brightnessPct == 20 && a.slotList()->rows()[0].colour.contrastPct == 120);
      a.nudgeBrightness(0, -1000);
      a.nudgeContrast(0, -1000);
      CHECK(a.slotList()->rows()[0].colour.brightnessPct == -20 && a.slotList()->rows()[0].colour.contrastPct == 80);
      a.nudgeBrightness(5000, 1);  // a row that does not exist is ignored
      a.nudgeContrast(-1, 1);
      auto withField = [&a](const QString& key, const QJsonValue& value) {
        QJsonObject changed = a.settingsJson();
        QJsonArray slotArray = changed.value(QStringLiteral("slots")).toArray();
        QJsonObject first = slotArray[0].toObject();
        first[key] = value;
        slotArray[0] = first;
        changed[QStringLiteral("slots")] = slotArray;
        return changed;
      };
      AppState bad;
      CHECK(!bad.applySettings(withField(QStringLiteral("brightnessPct"), 21)));
      CHECK(!bad.applySettings(withField(QStringLiteral("brightnessPct"), QStringLiteral("bright"))));
      CHECK(!bad.applySettings(withField(QStringLiteral("contrastPct"), 79)));
      CHECK(!bad.applySettings(withField(QStringLiteral("contrastPct"), 121)));
      a.nudgeBrightness(0, 10);
      a.nudgeContrast(0, 10);
      CHECK(a.slotList()->rows()[0].colour.brightnessPct == 0 && a.slotList()->rows()[0].colour.contrastPct == 100);
      const QJsonObject back = a.settingsJson().value(QStringLiteral("slots")).toArray()[0].toObject();
      CHECK(!back.contains(QStringLiteral("brightnessPct")) && !back.contains(QStringLiteral("contrastPct")));
    }
    // Colour bars are never kept: a restart always comes back with the pictures.
    a.setTestPicture(true);
    {
      AppState again;
      CHECK(a.testPicture() && again.applySettings(a.settingsJson()) && !again.testPicture());
      CHECK(!QJsonDocument(a.settingsJson()).toJson().contains("testPicture"));
    }
    a.setTestPicture(false);

    // How the screen looks: standard unless chosen, kept in the file only when not standard.
    {
      CHECK(a.textSize() == QStringLiteral("standard") && a.textScale() == 1.0 && !a.highContrast() && !a.touchMode());
      CHECK(!a.settingsJson().contains(QStringLiteral("look")));
      a.setTextSize(QStringLiteral("huge"));  // not a size: nothing changes
      CHECK(a.textSize() == QStringLiteral("standard"));
      a.setTextSize(QStringLiteral("xlarge"));
      a.setHighContrast(true);
      a.setTouchMode(true);
      CHECK(a.textScale() == 1.5);
      AppState again;
      CHECK(again.applySettings(a.settingsJson()));
      CHECK(again.textSize() == QStringLiteral("xlarge") && again.highContrast() && again.touchMode());
      // A file without the entry (older files) brings back the standard look.
      QJsonObject old = a.settingsJson();
      old.remove(QStringLiteral("look"));
      CHECK(again.applySettings(old) && again.textSize() == QStringLiteral("standard") && !again.highContrast() && !again.touchMode());
      // Wrong kinds are refused and change nothing.
      for (const QJsonValue& bad : {QJsonValue(QStringLiteral("large")), QJsonValue(QJsonObject{{QStringLiteral("textSize"), QStringLiteral("huge")}}),
                                    QJsonValue(QJsonObject{{QStringLiteral("textSize"), 2}}),
                                    QJsonValue(QJsonObject{{QStringLiteral("highContrast"), QStringLiteral("yes")}}),
                                    QJsonValue(QJsonObject{{QStringLiteral("touch"), 1}})}) {
        QJsonObject wrong = a.settingsJson();
        wrong[QStringLiteral("look")] = bad;
        AppState other;
        const QJsonObject keep = other.settingsJson();
        CHECK(!other.applySettings(wrong) && other.settingsJson() == keep);
      }
      a.setTextSize(QStringLiteral("standard"));
      a.setHighContrast(false);
      a.setTouchMode(false);
      CHECK(!a.settingsJson().contains(QStringLiteral("look")));
    }

    // The number over the outputs: only after the key, gone by itself, never during the show lock.
    {
      CHECK(!a.tagsVisible());
      a.setLocked(true);
      a.flashTags();
      CHECK(!a.tagsVisible());
      a.setLocked(false);
      a.flashTags();
      CHECK(a.tagsVisible());
      QEventLoop wait;
      QTimer::singleShot(backhaul::kTagFlashMs + 300, &wait, &QEventLoop::quit);
      wait.exec();
      CHECK(!a.tagsVisible());
      CHECK(!a.settingsJson().contains(QStringLiteral("tags")));
    }
    CHECK(!a.settingsJson().value(QStringLiteral("slots")).toArray()[0].toObject().contains(QStringLiteral("held")));

    AppState b;
    CHECK(b.applySettings(a.settingsJson()));
    CHECK(b.settingsJson() == a.settingsJson());
    CHECK(b.slotList()->rowCount() == 6);
    CHECK(slotData(b, 0, SlotModel::LabelRole).toString() == QStringLiteral("架空 一郎"));
    CHECK_NEAR(slotData(b, 0, SlotModel::GainRole).toDouble(), 1.5, 1e-9);
    CHECK(slotData(b, 0, SlotModel::DelayRole).toInt() == 120);
    CHECK(slotData(b, 0, SlotModel::FreezeOnLossRole).toBool());
    CHECK(slotData(b, 0, SlotModel::ChannelTextRole).toString() == QStringLiteral("ch 1・6"));
    CHECK(!b.audioAsio());
    CHECK(!b.cropSlides());
    // Nobody is in a meeting after loading.
    CHECK(slotData(b, 0, SlotModel::StateRole).toString() == QStringLiteral("unassigned"));

    // Anything that is not a settings object is refused and changes nothing.
    const QJsonObject good = a.settingsJson();
    auto refused = [&b, &good](QJsonObject changed) {
      const QJsonObject keep = b.settingsJson();
      const bool ok = b.applySettings(changed);
      return !ok && b.settingsJson() == keep && keep == good;
    };
    CHECK(refused(QJsonObject{}));
    QJsonObject o = good;
    o[QStringLiteral("format")] = 2;
    CHECK(refused(o));
    o = good;
    o[QStringLiteral("slots")] = QJsonArray{};
    CHECK(refused(o));
    o = good;
    o.remove(QStringLiteral("audio"));
    CHECK(refused(o));
    auto withSlotField = [&good](const QString& key, const QJsonValue& value) {
      QJsonObject changed = good;
      QJsonArray slotArray = changed[QStringLiteral("slots")].toArray();
      QJsonObject first = slotArray[0].toObject();
      first[key] = value;
      slotArray[0] = first;
      changed[QStringLiteral("slots")] = slotArray;
      return changed;
    };
    CHECK(refused(withSlotField(QStringLiteral("gainDb"), 99.0)));
    CHECK(refused(withSlotField(QStringLiteral("delayMs"), -5)));
    CHECK(refused(withSlotField(QStringLiteral("channels"), QJsonArray{0})));
    CHECK(refused(withSlotField(QStringLiteral("channels"), QJsonArray{33})));
    CHECK(refused(withSlotField(QStringLiteral("kind"), QStringLiteral("other"))));
    CHECK(refused(withSlotField(QStringLiteral("label"), 5)));
  }

  {  // the settings file
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("sub/settings.json"));
    {
      AppState a;
      SettingsSaver saver(a, path);
      CHECK(saver.load() == SettingsSaver::LoadResult::NoFile);
      CHECK(a.slotList()->rowCount() == 5);
      CHECK(saver.flush());                 // nothing changed: nothing written
      CHECK(!QFile::exists(path));
      a.setLabel(0, QStringLiteral("架空 一郎"));
      CHECK(saver.flush());
      CHECK(QFile::exists(path));
    }
    {
      AppState a;
      SettingsSaver saver(a, path);
      CHECK(saver.load() == SettingsSaver::LoadResult::Loaded);
      CHECK(slotData(a, 0, SlotModel::LabelRole).toString() == QStringLiteral("架空 一郎"));
    }
    {  // a damaged file is kept under another name, never overwritten
      QFile f(path);
      CHECK(f.open(QIODevice::WriteOnly));
      f.write("{ not json");
      f.close();
      AppState a;
      SettingsSaver saver(a, path);
      CHECK(saver.load() == SettingsSaver::LoadResult::Unreadable);
      CHECK(!saver.asidePath().isEmpty());
      CHECK(!QFile::exists(path));
      QFile aside(saver.asidePath());
      CHECK(aside.open(QIODevice::ReadOnly));
      CHECK(aside.readAll() == QByteArray("{ not json"));
      CHECK(a.slotList()->rowCount() == 5);
      a.setLabel(0, QStringLiteral("仮野 次郎"));
      CHECK(saver.flush());
      CHECK(QFile::exists(path));
    }
  }

  {  // video output: monitors and the slots they show
    AppState a;
    a.loadDefaults();
    int edits = 0;
    QObject::connect(&a, &AppState::settingsEdited, [&edits] { ++edits; });
    auto display = [&a](int row, int role) { return a.displays()->data(a.displays()->index(row), role); };

    a.setScreens({{QStringLiteral("op"), QStringLiteral("サンプルモニターA"), QStringLiteral("1920×1080・60Hz"), {}},
                  {QStringLiteral("out-a"), QStringLiteral("HDMI 2"), QStringLiteral("1920×1080・59.94Hz"), {}},
                  {QStringLiteral("out-b"), QStringLiteral("HDMI 3"), QStringLiteral("1920×1080・59.94Hz"), {}}},
                 QStringLiteral("op"));
    CHECK(a.displays()->rowCount() == 3);
    CHECK(display(0, DisplayModel::IsOperatorRole).toBool());
    CHECK(display(1, DisplayModel::SlotRole).toInt() == -1);
    CHECK(a.outputChoices().size() == 6);  // black + five slots
    CHECK(edits == 0);                     // plugging monitors in is not an edit

    a.setDisplayChoice(1, 1);  // HDMI 2 shows slot 1
    a.setDisplayChoice(2, 5);  // HDMI 3 shows the slide
    CHECK(display(1, DisplayModel::SlotRole).toInt() == 0);
    CHECK(display(1, DisplayModel::SlotTextRole).toString() == QStringLiteral("枠1　演者1"));
    CHECK(display(2, DisplayModel::SlotTextRole).toString() == QStringLiteral("S　スライド"));
    CHECK(slotData(a, 0, SlotModel::DisplayRole).toString() == QStringLiteral("HDMI 2"));
    CHECK(slotData(a, 4, SlotModel::DisplayRole).toString() == QStringLiteral("HDMI 3"));
    CHECK(edits == 2);
    a.setDisplayChoice(0, 2);   // the operator's monitor is never an output
    a.setDisplayChoice(1, 99);
    a.setDisplayChoice(9, 1);
    a.setDisplayChoice(1, 1);   // unchanged
    CHECK(edits == 2);
    CHECK(display(0, DisplayModel::SlotRole).toInt() == -1);

    // The label on the monitor follows the slot's name.
    a.setLabel(0, QStringLiteral("架空 一郎"));
    CHECK(display(1, DisplayModel::SlotTextRole).toString() == QStringLiteral("枠1　架空 一郎"));

    // Adding a person moves the slide down one row; its monitor keeps showing the slide.
    a.addPersonSlot();
    CHECK(display(2, DisplayModel::SlotTextRole).toString() == QStringLiteral("S　スライド"));
    CHECK(slotData(a, 5, SlotModel::DisplayRole).toString() == QStringLiteral("HDMI 3"));

    CHECK(a.gridChoices().size() == 3);  // none + the two outputs
    CHECK(a.gridChoice() == 0);
    a.setGridChoice(2);
    CHECK(a.gridChoice() == 2);
    a.setGridChoice(7);
    CHECK(a.gridChoice() == 2);

    // The monitors chosen as outputs, for the check before the show: two here, both connected.
    int chosen = -1, missing = -1;
    a.outputMonitors(&chosen, &missing);
    CHECK(chosen == 2 && missing == 0);
    a.setGridMode(true);  // the grid goes to one monitor of its own
    a.outputMonitors(&chosen, &missing);
    CHECK(chosen == 1 && missing == 0);
    a.setGridMode(false);

    // An unplugged monitor is remembered and comes back with its slot.
    a.setScreens({{QStringLiteral("op"), QStringLiteral("サンプルモニターA"), QString(), {}}}, QStringLiteral("op"));
    a.outputMonitors(&chosen, &missing);
    CHECK(chosen == 2 && missing == 2);
    CHECK(slotData(a, 0, SlotModel::DisplayRole).toString().isEmpty());
    AppState b;
    CHECK(b.applySettings(a.settingsJson()));
    CHECK(b.settingsJson() == a.settingsJson());
    b.setScreens({{QStringLiteral("out-a"), QStringLiteral("HDMI 2"), QString(), {}},
                  {QStringLiteral("out-b"), QStringLiteral("HDMI 3"), QString(), {}}},
                 QString());
    CHECK(slotData(b, 0, SlotModel::DisplayRole).toString() == QStringLiteral("HDMI 2"));
    CHECK(b.gridChoice() == 2);
    b.setDisplayChoice(0, 0);  // back to black
    CHECK(slotData(b, 0, SlotModel::DisplayRole).toString().isEmpty());

    // Files from before this page have no monitor entries and are still read.
    QJsonObject old = a.settingsJson();
    old.remove(QStringLiteral("outputs"));
    old.remove(QStringLiteral("gridScreen"));
    AppState c;
    CHECK(c.applySettings(old));
    // A monitor pointing at a slot that does not exist is refused.
    QJsonObject bad = a.settingsJson();
    bad[QStringLiteral("outputs")] = QJsonArray{QJsonObject{{QStringLiteral("screen"), QStringLiteral("x")}, {QStringLiteral("slot"), 50}}};
    CHECK(!c.applySettings(bad));
    bad[QStringLiteral("outputs")] = QStringLiteral("nope");
    CHECK(!c.applySettings(bad));
  }

  {  // the venue's frame rate: the output monitors are compared with it
    AppState a;
    a.loadDefaults();
    a.setRole(QStringLiteral("all"));
    int edits = 0;
    QObject::connect(&a, &AppState::settingsEdited, [&edits] { ++edits; });
    auto rateState = [&a](int row) { return a.displays()->data(a.displays()->index(row), DisplayModel::RateStateRole).toString(); };
    auto rough = [&a](int row) { return a.displays()->data(a.displays()->index(row), DisplayModel::RateRoughRole).toBool(); };
    const backhaul::RefreshRate ntsc = backhaul::exactRate(60000, 1001), sixty = backhaul::exactRate(60, 1);
    a.setScreens({{QStringLiteral("op"), QStringLiteral("サンプルモニターA"), QString(), sixty},
                  {QStringLiteral("out-a"), QStringLiteral("HDMI 2"), QString(), ntsc},
                  {QStringLiteral("out-b"), QStringLiteral("HDMI 3"), QString(), sixty},
                  {QStringLiteral("out-c"), QStringLiteral("HDMI 4"), QString(), sixty},
                  {QStringLiteral("out-d"), QStringLiteral("HDMI 5"), QString(), backhaul::approximateRate(60)},
                  {QStringLiteral("out-e"), QStringLiteral("HDMI 6"), QString(), backhaul::RefreshRate{}}},
                 QStringLiteral("op"));
    for (int i = 1; i <= 5; ++i) {
      if (i != 3) a.setDisplayChoice(i, i);  // HDMI 4 shows nothing
    }
    edits = 0;

    // Not chosen (the start): nothing is said about any monitor.
    CHECK(a.venueRate() == backhaul::VenueRate::Any && a.venueRateChoice() == 0);
    for (int i = 0; i < 6; ++i) CHECK(rateState(i).isEmpty() && !rough(i));
    CHECK(a.offRateNames().isEmpty() && a.outputsOffRate() == 0 && !a.roughRates());
    CHECK(!a.settingsJson().contains(QStringLiteral("venueRate")));

    a.setVenueRateChoice(1);  // 59.94Hz
    CHECK(edits == 1 && a.venueRateText() == QStringLiteral("59.94"));
    CHECK(rateState(0).isEmpty());                    // the operator's monitor: nothing
    CHECK(rateState(1) == QStringLiteral("same"));     // 60000/1001
    CHECK(rateState(2) == QStringLiteral("differs"));  // 60.00
    CHECK(rateState(3) == QStringLiteral("unused"));   // shows nothing
    CHECK(rateState(4) == QStringLiteral("unknown") && rough(4));  // a rounded 60 cannot tell
    CHECK(rateState(5) == QStringLiteral("unknown") && !rough(5));  // not read at all
    CHECK(a.offRateNames() == QStringList{QStringLiteral("HDMI 3")});
    CHECK(a.offRateHz() == QStringList{QStringLiteral("60")});
    CHECK(a.outputsOffRate() == 1 && a.roughRates());

    a.setVenueRateChoice(2);  // 60.00Hz: the other way round
    CHECK(a.venueRateText() == QStringLiteral("60.00"));
    CHECK(rateState(1) == QStringLiteral("differs") && rateState(2) == QStringLiteral("same"));
    CHECK(a.offRateHz() == QStringList{QStringLiteral("59.94")});
    a.setVenueRateChoice(3);  // 50Hz: every one that was read differs, the rounded one too
    CHECK(a.outputsOffRate() == 3 && rateState(4) == QStringLiteral("differs"));
    CHECK(a.offRateNames() == (QStringList{QStringLiteral("HDMI 2"), QStringLiteral("HDMI 3"), QStringLiteral("HDMI 5")}));

    // The 2×2 grid's monitor is checked too, even when it shows no slot of its own.
    a.setVenueRateChoice(1);
    a.setGridChoice(3);  // the third output monitor: HDMI 4
    CHECK(rateState(3) == QStringLiteral("differs") && a.outputsOffRate() == 2);
    a.setGridChoice(0);
    CHECK(rateState(3) == QStringLiteral("unused"));

    // A monitor whose rate changes in Windows: the marks follow the new list.
    a.setScreens({{QStringLiteral("op"), QStringLiteral("サンプルモニターA"), QString(), sixty},
                  {QStringLiteral("out-a"), QStringLiteral("HDMI 2"), QString(), ntsc},
                  {QStringLiteral("out-b"), QStringLiteral("HDMI 3"), QString(), ntsc}},
                 QStringLiteral("op"));
    CHECK(rateState(2) == QStringLiteral("same") && a.outputsOffRate() == 0);

    // Wrong choices and the show lock change nothing.
    edits = 0;
    a.setVenueRateChoice(4);
    a.setVenueRateChoice(-1);
    a.setVenueRateChoice(1);  // unchanged
    a.setLocked(true);
    a.setVenueRateChoice(3);
    CHECK(a.venueRateChoice() == 1 && edits == 0);
    a.setLocked(false);

    // Kept in the settings and in projects; older files mean "not chosen".
    CHECK(a.settingsJson().value(QStringLiteral("venueRate")).toString() == QStringLiteral("59.94"));
    for (const int choice : {1, 2, 3}) {
      a.setVenueRateChoice(choice);
      AppState b;
      CHECK(b.applySettings(a.settingsJson()) && b.venueRateChoice() == choice);
    }
    {
      QJsonObject old = a.settingsJson();
      old.remove(QStringLiteral("venueRate"));
      AppState b;
      b.setVenueRateChoice(2);
      CHECK(b.applySettings(old) && b.venueRate() == backhaul::VenueRate::Any);
    }
    for (const QJsonValue& wrong : {QJsonValue(QStringLiteral("25")), QJsonValue(59.94), QJsonValue(true)}) {
      QJsonObject bad = a.settingsJson();
      bad[QStringLiteral("venueRate")] = wrong;
      AppState b;
      b.loadDefaults();
      CHECK(!b.applySettings(bad) && b.venueRate() == backhaul::VenueRate::Any);
    }
    a.loadDefaults();
    CHECK(a.venueRate() == backhaul::VenueRate::Any);
  }


  {  // roles: what this PC is for
    AppState a;
    a.loadDefaults();
    CHECK(a.role().isEmpty());          // a fresh PC has to be told
    CHECK(!a.handlesAudio());           // and stays silent until then
    a.setRole(QStringLiteral("everything")); // unknown names change nothing
    CHECK(a.role().isEmpty());
    a.setRole(QStringLiteral("all"));
    CHECK(a.role() == QStringLiteral("all") && a.handlesAudio());
    CHECK(a.slotActive(0) && a.slotActive(3) && a.slotActive(4) && !a.slotActive(5) && !a.slotActive(-1));

    a.setRole(QStringLiteral("camera"));
    CHECK(!a.handlesAudio());
    CHECK(a.slotActive(0) && !a.slotActive(1) && !a.slotActive(4));
    a.setRole(QStringLiteral("twoshot"));
    CHECK(a.slotActive(0) && a.slotActive(1) && !a.slotActive(2) && !a.slotActive(4));

    // The slide PC uses the slide slot and nobody else.
    a.setRole(QStringLiteral("slide"));
    CHECK(a.shareRow() == 4 && a.roleRow() == 4);
    CHECK(a.slotActive(4) && !a.slotActive(0) && !a.slotActive(3));
    CHECK(!a.handlesAudio() && a.receivesVideo());
    a.setRole(QStringLiteral("twoshot"));
    CHECK(a.roleRow() == 0);

    // The role's one picture goes to one monitor; the operator's own monitor is never offered.
    a.setScreens({{QStringLiteral("op"), QStringLiteral("サンプルモニターA"), QString(), {}},
                  {QStringLiteral("out-a"), QStringLiteral("HDMI 2"), QString(), {}},
                  {QStringLiteral("out-b"), QStringLiteral("HDMI 3"), QString(), {}}},
                 QStringLiteral("op"));
    CHECK(a.gridChoices().size() == 3 && a.roleOutputChoice() == 0);
    a.setRoleOutputChoice(2);
    CHECK(a.roleOutputChoice() == 2);
    CHECK(a.displays()->rows()[0].slot == -1 && a.displays()->rows()[1].slot == -1 && a.displays()->rows()[2].slot == 0);
    a.setRoleOutputChoice(7);  // not a monitor: ignored
    CHECK(a.roleOutputChoice() == 2);

    // Two-shot options and the role survive a restart.
    a.setTwoShotFill(false);
    a.setTwoShotSolo(true);
    a.swapTwoShot();
    CHECK(a.twoShotLeft() == 1 && a.twoShotRight() == 0);
    AppState b;
    CHECK(b.applySettings(a.settingsJson()));
    CHECK(b.role() == QStringLiteral("twoshot") && !b.twoShotFill() && b.twoShotSolo() && b.twoShotLeft() == 1);
    b.setScreens({{QStringLiteral("out-b"), QStringLiteral("HDMI 3"), QString(), {}}}, QString());
    CHECK(b.roleOutputChoice() == 1);

    // The slide PC sends the slide slot to that same monitor.
    a.setRole(QStringLiteral("slide"));
    CHECK(a.displays()->rows()[2].slot == 4 && a.displays()->rows()[1].slot == -1);

    // The slot-by-monitor table of the do-everything role is untouched by all this.
    a.setRole(QStringLiteral("all"));
    CHECK(a.displays()->rows()[2].slot == -1);

    // PCs that show no pictures open no output window, even on monitors set up for "everything".
    a.setDisplayChoice(1, 1);
    CHECK(a.displays()->rows()[1].slot == 0);
    a.setRole(QStringLiteral("audio"));
    CHECK(a.displays()->rows()[1].slot == -1 && a.displays()->rows()[2].slot == -1);
    a.setRole(QStringLiteral("return"));
    CHECK(a.displays()->rows()[1].slot == -1 && a.displays()->rows()[2].slot == -1);
    a.setRole(QStringLiteral("all"));
    CHECK(a.displays()->rows()[1].slot == 0);  // the set-up is still there
    a.setDisplayChoice(1, 0);

    // The word on the slide output while nobody shares: kept, held to a sane length, may be empty.
    CHECK(a.standbyText() == QStringLiteral("SLIDE"));
    a.setStandbyText(QStringLiteral("SAMPLE SLIDE PC 1"));
    a.setStandbyText(QString(100, QLatin1Char('x')));
    CHECK(a.standbyText().size() == AppState::kMaxStandbyLength);
    a.setStandbyText(QString());
    {
      AppState kept;
      CHECK(kept.applySettings(a.settingsJson()));
      CHECK(kept.standbyText().isEmpty());
      a.setStandbyText(QStringLiteral("SAMPLE SLIDE PC 1"));
      CHECK(kept.applySettings(a.settingsJson()));
      CHECK(kept.standbyText() == QStringLiteral("SAMPLE SLIDE PC 1"));
      QJsonObject before = a.settingsJson();
      before.remove(QStringLiteral("standbyText"));
      CHECK(kept.applySettings(before));
      CHECK(kept.standbyText() == QStringLiteral("SLIDE"));  // files from before this existed
      before[QStringLiteral("standbyText")] = 7;
      CHECK(!kept.applySettings(before));
      kept.loadDefaults();
      CHECK(kept.standbyText() == QStringLiteral("SLIDE"));
    }

    // Files from before roles existed belong to PCs that did everything.
    QJsonObject old = a.settingsJson();
    old.remove(QStringLiteral("role"));
    old.remove(QStringLiteral("roleScreen"));
    old.remove(QStringLiteral("twoShot"));
    AppState c;
    CHECK(c.applySettings(old));
    CHECK(c.role() == QStringLiteral("all"));
    // Damaged role entries are refused as a whole.
    QJsonObject bad = a.settingsJson();
    bad[QStringLiteral("role")] = QStringLiteral("everything");
    CHECK(!c.applySettings(bad));
    bad = a.settingsJson();
    bad[QStringLiteral("twoShot")] = QStringLiteral("yes");
    CHECK(!c.applySettings(bad));
    // A two-shot needs two person slots.
    bad = a.settingsJson();
    bad[QStringLiteral("role")] = QStringLiteral("twoshot");
    QJsonArray one;
    one.push_back(bad.value(QStringLiteral("slots")).toArray().at(0));
    bad[QStringLiteral("slots")] = one;
    bad[QStringLiteral("outputs")] = QJsonArray{};
    CHECK(!c.applySettings(bad));
    bad[QStringLiteral("role")] = QStringLiteral("camera");
    CHECK(c.applySettings(bad));
    c.setRole(QStringLiteral("twoshot"));  // chosen by hand: the second slot is added
    CHECK(c.slotList()->rowCount() == 2 && c.slotActive(1));
    CHECK(c.shareRow() == -1);
    c.setRole(QStringLiteral("slide"));    // no slide slot in that file: one is added
    CHECK(c.slotList()->rowCount() == 3 && c.shareRow() == 2 && c.slotActive(2));
    CHECK(slotData(c, 2, SlotModel::IsShareRole).toBool());
  }

  {  // two-shot: which halves are drawn, and who is where
    AppState a;
    loadDemo(a);  // slot 1 has a picture, slot 2's camera is off (name card)
    a.setRole(QStringLiteral("twoshot"));
    CHECK(a.twoShotSplit() == 0);
    a.setTwoShotSolo(true);
    CHECK(a.twoShotSplit() == 1);   // the left person alone
    a.swapTwoShot();
    CHECK(a.twoShotSplit() == 2);   // the same person, now on the right
    a.swapTwoShot();

    // Pickers: entry 0 is nobody; this PC itself is not offered.
    const QStringList names = a.pickNames();
    CHECK(names.size() == a.participantCount());  // everyone but self, plus "nobody"
    const int left = a.twoShotLeftPick();
    const int right = a.twoShotRightPick();
    CHECK(left > 0 && right > 0 && left != right);
    // Picking the right-hand person for the left side moves them: nobody is in two slots.
    a.pickForSlot(0, right);
    CHECK(a.twoShotLeftPick() == right && a.twoShotRightPick() == 0);
    CHECK(slotData(a, 1, SlotModel::StateRole).toString() == QStringLiteral("unassigned"));
    CHECK(slotData(a, 1, SlotModel::ZoomNameRole).toString().isEmpty());
    a.pickForSlot(0, 0);  // nobody
    CHECK(a.twoShotLeftPick() == 0);
    CHECK(slotData(a, 0, SlotModel::StateRole).toString() == QStringLiteral("unassigned"));
    a.pickForSlot(3, 1);  // a slot the role does not use: refused
    CHECK(slotData(a, 3, SlotModel::ZoomNameRole).toString() == QStringLiteral("Reida Mina"));
    a.pickForSlot(0, 99);
    CHECK(a.twoShotLeftPick() == 0);

    // A role that does not use a slot empties it but keeps its Zoom name for later.
    AppState b;
    loadDemo(b);
    b.setRole(QStringLiteral("camera"));
    CHECK(b.twoShotSplit() == 0);
    CHECK(slotData(b, 0, SlotModel::StateRole).toString() == QStringLiteral("ok"));
    CHECK(slotData(b, 1, SlotModel::StateRole).toString() == QStringLiteral("unassigned"));
    CHECK(slotData(b, 1, SlotModel::ZoomNameRole).toString() == QStringLiteral("Mihon Hanako"));
    CHECK(personData(b, 1, ParticipantModel::InSlotRole).toBool() == false);
    CHECK(personData(b, 0, ParticipantModel::InSlotRole).toBool());
  }

  {  // language: English unless chosen otherwise; the texts in the code are Japanese
    AppState a;
    a.loadDefaults();
    CHECK(a.language() == QStringLiteral("en"));
    int changes = 0;
    QObject::connect(&a, &AppState::languageChanged, &a, [&changes] { ++changes; });
    a.setLanguage(QStringLiteral("fr"));  // not offered
    a.setLanguage(QStringLiteral("en"));  // no change
    CHECK(changes == 0 && a.language() == QStringLiteral("en"));
    a.setLanguage(QStringLiteral("ja"));
    CHECK(changes == 1 && a.language() == QStringLiteral("ja"));
    AppState kept;
    CHECK(kept.applySettings(a.settingsJson()));
    CHECK(kept.language() == QStringLiteral("ja"));
    QJsonObject old = a.settingsJson();
    old.remove(QStringLiteral("language"));  // a file from before there was a choice
    CHECK(kept.applySettings(old) && kept.language() == QStringLiteral("ja"));
    old[QStringLiteral("language")] = QStringLiteral("xx");
    CHECK(!kept.applySettings(old));

    // Without the dictionary a text is what the code says; with it, English.
    CHECK(T("会議に入る") == QString::fromUtf8("会議に入る"));
    DictionaryTranslator english;
    CHECK(!english.isEmpty() && english.size() > 400);
    CHECK(english.translate("Anything", "会議に入る", nullptr, -1) == QStringLiteral("Join"));
    CHECK(english.translate("SettingsZoom", "参加者", nullptr, -1) == QStringLiteral("Participant"));
    CHECK(english.translate("ParticipantList", "参加者", nullptr, -1) == QStringLiteral("Participants"));  // per screen
    CHECK(english.translate("Anything", "辞書にない文", nullptr, -1).isEmpty());  // unknown: shown as it is
    CHECK(english.translate("Anything", "毎秒", nullptr, -1) == QString(QChar(0x200b)));  // a fragment English has no word for
    QCoreApplication::installTranslator(&english);
    CHECK(T("会議に入る") == QStringLiteral("Join"));
    CHECK(T(std::string("会議に入れませんでした")) == QStringLiteral("Could not join the meeting"));
    CHECK(T(std::string("辞書にない文")) == QString::fromUtf8("辞書にない文"));
    CHECK(T("入力 %1-%2").arg(3).arg(4) == QStringLiteral("Input 3-4"));
    QCoreApplication::removeTranslator(&english);
    CHECK(T("会議に入る") == QString::fromUtf8("会議に入る"));

    // The monitor table is written in C++: it follows a language switch once it is retranslated.
    AppState shown;
    shown.setScreens({{QStringLiteral("a"), QStringLiteral("Sample Monitor A"), QStringLiteral("1920×1080"), {}}}, QStringLiteral("a"));
    const QModelIndex operatorRow = shown.displays()->index(0);
    QCoreApplication::installTranslator(&english);
    shown.retranslateTexts();
    CHECK(shown.displays()->data(operatorRow, DisplayModel::SlotTextRole).toString() == QStringLiteral("Operation screen (this PC's screen)"));
    QCoreApplication::removeTranslator(&english);
    CHECK(shown.displays()->data(operatorRow, DisplayModel::SlotTextRole).toString() == QStringLiteral("Operation screen (this PC's screen)"));  // not yet
    shown.retranslateTexts();
    CHECK(shown.displays()->data(operatorRow, DisplayModel::SlotTextRole).toString() == QString::fromUtf8("操作画面（このPCの画面）"));
  }

  {  // Names of the output channels, and what each output device remembers
    AppState a;
    a.loadDefaults();
    CHECK(a.channelNames().size() == 32 && a.channelName(1).isEmpty());
    a.setAudioDeviceName(QStringLiteral("Sample Dante Card"));
    int edits = 0;
    QObject::connect(&a, &AppState::settingsEdited, [&] { ++edits; });
    a.setChannelName(1, QStringLiteral("  FOH\tL  "));
    a.setChannelName(2, QStringLiteral("FOH R"));
    CHECK(a.channelName(1) == QStringLiteral("FOH L") && edits == 2);
    a.setChannelName(1, QStringLiteral("FOH L"));
    CHECK(edits == 2);  // no change, nothing to keep
    a.setChannelName(0, QStringLiteral("x"));
    a.setChannelName(33, QStringLiteral("x"));
    a.setChannelName(3, QString(40, QLatin1Char('x')));
    CHECK(a.channelName(3).size() == 16 && edits == 3);
    a.setChannelName(3, QString());
    CHECK(a.channelName(3).isEmpty() && a.channelName(0).isEmpty() && a.channelName(33).isEmpty());

    // Written and read back as they were; a file without names reads as no names.
    AppState b;
    CHECK(b.applySettings(a.settingsJson()) && b.channelName(2) == QStringLiteral("FOH R") && b.settingsJson() == a.settingsJson());
    QJsonObject old = a.settingsJson();
    QJsonObject oldAudio = old.value(QStringLiteral("audio")).toObject();
    oldAudio.remove(QStringLiteral("channelNames"));
    old[QStringLiteral("audio")] = oldAudio;
    CHECK(b.applySettings(old) && b.channelName(2).isEmpty());

    // Leaving the device keeps its names and assignments; coming back restores them.
    a.toggleRoute(0, 5);  // slot 1 now goes to ch 1 and ch 5
    const quint32 withFive = a.slotList()->rows()[0].channels;
    a.setAudioDeviceName(QStringLiteral("Sample USB Interface"));
    CHECK(a.channelName(1).isEmpty() && a.channelName(2).isEmpty());  // a device never used here: no names...
    CHECK(a.slotList()->rows()[0].channels == withFive);              // ...and the assignments stay as they were
    a.setChannelName(1, QStringLiteral("Stage 1"));
    a.toggleRoute(0, 5);
    CHECK(a.slotList()->rows()[0].channels != withFive);
    a.setAudioDeviceName(QStringLiteral("Sample Dante Card"));
    CHECK(a.channelName(1) == QStringLiteral("FOH L") && a.channelName(2) == QStringLiteral("FOH R"));
    CHECK(a.slotList()->rows()[0].channels == withFive);
    a.setAudioDeviceName(QStringLiteral("Sample USB Interface"));
    CHECK(a.channelName(1) == QStringLiteral("Stage 1") && a.slotList()->rows()[0].channels != withFive);
    // Choosing "no device" leaves everything as it is.
    a.setAudioDeviceName(QString());
    CHECK(a.channelName(1) == QStringLiteral("Stage 1"));

    // The remembered devices go into the file and come back from it (the current one is not written twice).
    a.setAudioDeviceName(QStringLiteral("Sample USB Interface"));
    const QJsonObject saved = a.settingsJson();
    const QJsonArray profiles = saved.value(QStringLiteral("audio")).toObject().value(QStringLiteral("profiles")).toArray();
    CHECK(profiles.size() == 1 && profiles[0].toObject().value(QStringLiteral("device")).toString() == QStringLiteral("Sample Dante Card"));
    AppState c;
    CHECK(c.applySettings(saved) && c.settingsJson() == saved);
    c.setAudioDeviceName(QStringLiteral("Sample Dante Card"));
    CHECK(c.channelName(2) == QStringLiteral("FOH R") && c.slotList()->rows()[0].channels == withFive);

    // Wrong shapes are refused and nothing changes.
    const QJsonObject good = c.settingsJson();
    auto refusedAudio = [&](const char* key, const QJsonValue& value) {
      QJsonObject o = good;
      QJsonObject au = o.value(QStringLiteral("audio")).toObject();
      au[QLatin1String(key)] = value;
      o[QStringLiteral("audio")] = au;
      const QJsonObject keep = c.settingsJson();
      return !c.applySettings(o) && c.settingsJson() == keep;
    };
    CHECK(refusedAudio("channelNames", QStringLiteral("FOH")));
    CHECK(refusedAudio("channelNames", QJsonArray{1, 2}));
    QJsonArray tooMany;
    for (int i = 0; i < 33; ++i) tooMany.push_back(QStringLiteral("x"));
    CHECK(refusedAudio("channelNames", tooMany));
    CHECK(refusedAudio("profiles", QStringLiteral("x")));
    CHECK(refusedAudio("profiles", QJsonArray{QStringLiteral("x")}));
    QJsonObject noRoutes{{QStringLiteral("device"), QStringLiteral("d")}, {QStringLiteral("channelNames"), QJsonArray{}}};
    CHECK(refusedAudio("profiles", QJsonArray{noRoutes}));
    QJsonObject badChannel{{QStringLiteral("device"), QStringLiteral("d")}, {QStringLiteral("channelNames"), QJsonArray{}},
                           {QStringLiteral("routes"), QJsonArray{QJsonArray{33}}}};
    CHECK(refusedAudio("profiles", QJsonArray{badChannel}));
    QJsonObject noDevice{{QStringLiteral("device"), QString()}, {QStringLiteral("channelNames"), QJsonArray{}}, {QStringLiteral("routes"), QJsonArray{}}};
    CHECK(refusedAudio("profiles", QJsonArray{noDevice}));
  }
  {  // A file with a bad "plugins" part is refused before anything is replaced
    AppState a;
    a.loadDefaults();
    a.setLabel(0, QStringLiteral("架空 一郎"));
    QJsonObject o = a.settingsJson();
    QJsonArray slotArray = o.value(QStringLiteral("slots")).toArray();
    QJsonObject first = slotArray[0].toObject();
    first[QStringLiteral("label")] = QStringLiteral("別の名前");
    slotArray[0] = first;
    o[QStringLiteral("slots")] = slotArray;
    o[QStringLiteral("plugins")] = 5;
    const QJsonObject keep = a.settingsJson();
    CHECK(!a.applySettings(o) && a.settingsJson() == keep);
  }

  if (testing::failures() == 0) {
    std::printf("all app state tests passed\n");
    return 0;
  }
  std::printf("%d check(s) failed\n", testing::failures());
  return 1;
}
