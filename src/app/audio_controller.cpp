#include "audio_controller.h"
#include "dictionary_translator.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <chrono>
#include <cmath>

#include "app_state.h"
#include "core/rate_bridge.h"
#include "core/recovery.h"
#include "file_pick.h"

AudioController::AudioController(AppState& app, std::unique_ptr<backhaul::AudioOutput> output,
                                 std::unique_ptr<backhaul::AudioOutput> asio,
                                 std::unique_ptr<backhaul::AudioInput> input, QObject* parent)
    : QObject(parent), app_(app), output_(std::move(output)), asio_(std::move(asio)), input_(std::move(input)) {
  sink_.feed = &feed_;
  micLevels_ = {0.0, 0.0};
  if (app_.demo_) {  // made-up levels for the demo picture
    outputLevels_ = {0.62, 0.38, 0.0, 0.47, 0.0, 0.0, 0.0, 0.0};
    outputLimited_ = {true, false, false, false, false, false, false, false};  // to show the sign
    micLevels_ = {0.6, 0.55};
  }
  for (int i = 0; i < kSources; ++i) {
    recordOn_.push_back(false);
    recordFailed_.push_back(false);
    recordTexts_.push_back(QString());
  }
  if (app_.demo_) {  // for the demo picture: the second slot is being recorded
    recordOn_[1] = true;
    recordTexts_[1] = T("録音中　%1").arg(QStringLiteral("00:12:34"));
  }
  stereo_ = app_.sendStereo();
  mixer_.limiter().setEnabled(app_.limitOutputs());
  mixer_.setAllMixChannel(app_.allMixChannel() - 1);
  connect(&app_, &AppState::changed, this, [this] {
    stereo_ = app_.sendStereo();
    mixer_.limiter().setEnabled(app_.limitOutputs());
    mixer_.setAllMixChannel(app_.allMixChannel() - 1);
  });
  SlotModel* list = app_.slotList();
  connect(list, &QAbstractItemModel::dataChanged, this, [this] { syncSlots(); });
  connect(list, &QAbstractItemModel::modelReset, this, [this] {
    stopRecordings();  // the rows may mean other slots now (a project was opened)
    syncSlots();
  });
  connect(list, &QAbstractItemModel::rowsInserted, this, [this] { syncSlots(); });
  connect(list, &QAbstractItemModel::rowsMoved, this,
          [this](const QModelIndex&, int start, int, const QModelIndex&, int destination) {
            // Sound still in the delay of a source belongs to the person who stood there before.
            const int first = std::min(start, destination), last = std::max(start, destination);
            for (int i = first; i <= last && i < kSources; ++i) mixer_.flush(i);
            syncSlots();
          });
  syncSlots();
  timer_.setInterval(100);
  connect(&timer_, &QTimer::timeout, this, [this] { tick(); });
  timer_.start();
  sweepTimer_.setInterval(2000);
  connect(&sweepTimer_, &QTimer::timeout, this, [this] { sweepStep(); });
  refreshDevices();
  refreshMics();
  connect(&app_, &AppState::roleChanged, this, [this] {
    stopTest();  // a test signal never outlives the screen it was started from
    if (!app_.playsAudio()) stopRecordings();  // no slot's sound arrives here any more
    if (!app_.sendsAudio()) stopMic();
    if (wantsOutput()) {
      if (deviceIndex_ == 0) startSaved();
      if (app_.sendsAudio() && micIndex_ == 0) startSavedMic();
      return;
    }
    // This PC's role leaves the sound to another PC: nothing may come out here.
    if (output_ != nullptr) output_->stop();
    if (asio_ != nullptr) asio_->stop();
    deviceIndex_ = 0;
    onSpare_ = mainBack_ = false;
    problem_.clear();
    app_.audioOk_ = false;
    app_.notifyChanged();
    emit changed();
    // A PC that only sends (the return role with a Windows recording device) needs no
    // output device, but its recording device still has to come back.
    if (app_.sendsAudio() && micIndex_ == 0) startSavedMic();
  });
}

AudioController::~AudioController() {
  recorder_.stopAll();  // before the devices go: what is waiting is written and the files are closed
  pumpStop_ = true;
  if (pumpThread_.joinable()) pumpThread_.join();
  if (asio_ != nullptr) asio_->setInputSink(nullptr);
  if (input_ != nullptr) input_->stop();
  if (output_ != nullptr) output_->stop();
  if (asio_ != nullptr) asio_->stop();
}

// The output device runs on a PC that plays the meeting's voices, and also on a PC that
// only sends when its inputs are ASIO inputs (they belong to the running ASIO device).
bool AudioController::wantsOutput() const {
  return app_.playsAudio() || (app_.sendsAudio() && app_.audioAsio());
}

backhaul::AudioOutput* AudioController::active() const {
  return app_.audioAsio() ? asio_.get() : output_.get();
}

void AudioController::setAsio(bool asio) {
  if (asio == app_.audioAsio() || (asio && asio_ == nullptr)) return;
  stopTest();
  stopMic();
  app_.setMicDeviceName(QString());  // the two methods name their inputs differently
  if (active() != nullptr) active()->stop();
  devices_.clear();
  deviceIndex_ = 0;
  onSpare_ = mainBack_ = false;
  problem_.clear();
  app_.audioOk_ = false;
  app_.setAudioDeviceName(QString());  // takes the spare with it: the two methods name devices differently
  app_.setAudioAsio(asio);
  refreshDevices();
  refreshMics();
}

QStringList AudioController::deviceNames() const {
  QStringList names{T("出さない")};
  for (const backhaul::AudioDevice& d : devices_) names.push_back(QString::fromStdString(d.name));
  return names;
}

void AudioController::refreshDevices() {
  if (active() == nullptr) {
    devices_.clear();
    deviceIndex_ = 0;
    emit changed();
    return;
  }
  const QString current = deviceIndex_ > 0 ? QString::fromStdString(devices_[static_cast<std::size_t>(deviceIndex_ - 1)].id) : QString();
  devices_ = active()->devices();
  deviceIndex_ = 0;
  for (std::size_t i = 0; i < devices_.size(); ++i) {
    if (!current.isEmpty() && QString::fromStdString(devices_[i].id) == current) deviceIndex_ = static_cast<int>(i) + 1;
  }
  emit changed();
}

bool AudioController::startDevice(int index) {
  if (active() == nullptr || index < 1 || index > static_cast<int>(devices_.size())) return false;
  if (!wantsOutput()) {
    problem_ = T("このPCの役割では音を出しません（役割を「音声」か「1台でぜんぶ」にすると出せます）");
    emit changed();
    return false;
  }
  stopTest();  // another device, other speakers: the operator starts the check again
  const backhaul::AudioDevice& device = devices_[static_cast<std::size_t>(index - 1)];
  std::string error;
  rateRefused_ = false;
  if (!active()->start(device.id, &mixer_, &error)) {
    deviceIndex_ = 0;
    const int refused = active()->refusedRate();
    rateRefused_ = refused > 0;
    problem_ = rateRefused_
                   ? T("この機器から音を出せませんでした：この周波数（%1）には対応していません。機器を44.1／48／88.2／96kHzのどれかにしてください")
                         .arg(QString::fromStdString(backhaul::rateLabel(refused)))
                   : T("この機器から音を出せませんでした：%1").arg(QString::fromStdString(error));
    app_.audioOk_ = false;
    app_.notifyChanged();
    emit changed();
    return false;
  }
  deviceIndex_ = index;
  problem_.clear();
  app_.audioOk_ = true;
  app_.audioChannels_ = std::min(active()->channels(), backhaul::AudioMixer::kMaxChannels);
  app_.audioSampleRate_ = active()->deviceRate();  // the device's own; inside it is always 48 kHz
  app_.notifyChanged();
  emit changed();
  if (app_.audioAsio()) {  // the ASIO inputs belong to the device that just started
    refreshMics();
    if (app_.sendsAudio()) startSavedMic();
  }
  return true;
}

void AudioController::chooseDevice(int index) {
  if (active() == nullptr || index < 0 || index > static_cast<int>(devices_.size())) return;
  if (index == 0) {
    stopTest();
    if (app_.audioAsio()) stopMic();
    active()->stop();
    deviceIndex_ = 0;
    onSpare_ = mainBack_ = false;
    problem_.clear();
    app_.audioOk_ = false;
    app_.setAudioDeviceName(QString());
    app_.notifyChanged();
    emit changed();
    return;
  }
  // Remember the choice even when it cannot start right now: it is what the operator wants.
  app_.setAudioDeviceName(QString::fromStdString(devices_[static_cast<std::size_t>(index - 1)].name));
  onSpare_ = mainBack_ = false;
  startDevice(index);
}

void AudioController::startSaved() {
  if (!app_.audioAsio() && app_.sendsAudio() && micIndex_ == 0) startSavedMic();
  if (app_.audioDeviceName_.isEmpty() || !wantsOutput()) return;
  if (active() == nullptr) {
    problem_ = app_.audioAsio() ? T("このプログラムにはASIOが入っていません。方式を選び直してください")
                                : T("このPCでは音を出せません");
    emit changed();
    return;
  }
  refreshDevices();
  for (std::size_t i = 0; i < devices_.size(); ++i) {
    if (QString::fromStdString(devices_[i].name) == app_.audioDeviceName_) {
      startDevice(static_cast<int>(i) + 1);
      return;
    }
  }
  problem_ = T("前回の機器「%1」が見つかりません").arg(app_.audioDeviceName_);
  emit changed();
}

void AudioController::reloadSaved() {
  stopTest();
  stopMic();
  if (output_ != nullptr) output_->stop();
  if (asio_ != nullptr) asio_->stop();
  deviceIndex_ = 0;
  onSpare_ = mainBack_ = false;
  problem_.clear();
  app_.audioOk_ = false;
  stereo_ = app_.sendStereo();
  syncSlots();
  refreshDevices();
  refreshMics();
  app_.notifyChanged();
  emit changed();
  startSaved();
}

// ---- recording side ----

bool AudioController::micAvailable() const { return app_.audioAsio() ? asio_ != nullptr : input_ != nullptr; }

QStringList AudioController::micNames() const {
  QStringList names{T("使わない")};
  if (app_.audioAsio()) {
    for (int i = 0; i < micPairs_; ++i) names.push_back(T("入力 %1-%2").arg(i * 2 + 1).arg(i * 2 + 2));
  } else {
    for (const backhaul::AudioDevice& d : mics_) names.push_back(QString::fromStdString(d.name));
  }
  return names;
}

void AudioController::refreshMics() {
  if (app_.audioAsio()) {
    mics_.clear();
    const int inputs = asio_ != nullptr && asio_->running() ? asio_->inputChannels() : 0;
    micPairs_ = (inputs + 1) / 2;
    if (micIndex_ > micPairs_) stopMic();
  } else {
    micPairs_ = 0;
    const QString current = micIndex_ > 0 && micIndex_ <= static_cast<int>(mics_.size())
                                ? QString::fromStdString(mics_[static_cast<std::size_t>(micIndex_ - 1)].id)
                                : QString();
    mics_ = input_ != nullptr ? input_->devices() : std::vector<backhaul::AudioDevice>{};
    micIndex_ = 0;
    for (std::size_t i = 0; i < mics_.size(); ++i) {
      if (!current.isEmpty() && QString::fromStdString(mics_[i].id) == current) micIndex_ = static_cast<int>(i) + 1;
    }
  }
  emit changed();
}

void AudioController::stopMic() {
  if (asio_ != nullptr) asio_->setInputSink(nullptr);
  if (input_ != nullptr) input_->stop();
  if (micIndex_ == 0 && micProblem_.isEmpty()) return;
  micIndex_ = 0;
  micProblem_.clear();
  emit changed();
}

bool AudioController::startMic(int index) {
  if (!app_.sendsAudio()) {
    micProblem_ = T("このPCの今の設定ではZoomへ音を送りません（役割「音声」「返し」か、「1台でぜんぶ」で設定の「返し」を「送る」にすると送れます）");
    emit changed();
    return false;
  }
  if (app_.audioAsio()) {
    if (asio_ == nullptr || !asio_->running() || index < 1 || index > micPairs_) {
      micIndex_ = 0;
      micProblem_ = T("ASIOの入力は、スピーカー側の機器を選んでから選べます");
      emit changed();
      return false;
    }
    sink_.firstChannel = (index - 1) * 2;
    asio_->setInputSink(&sink_);
  } else {
    if (input_ == nullptr || index < 1 || index > static_cast<int>(mics_.size())) return false;
    sink_.firstChannel = 0;
    std::string error;
    if (!input_->start(mics_[static_cast<std::size_t>(index - 1)].id, &sink_, &error)) {
      micIndex_ = 0;
      micProblem_ = T("この機器から音を取り込めませんでした：%1").arg(QString::fromStdString(error));
      emit changed();
      return false;
    }
  }
  micIndex_ = index;
  micProblem_.clear();
  if (!pumpByHand_ && !pumpThread_.joinable()) pumpThread_ = std::thread([this] { pump(); });
  emit changed();
  return true;
}

void AudioController::chooseMic(int index) {
  const int count = static_cast<int>(micNames().size()) - 1;
  if (!micAvailable() || index < 0 || index > count) return;
  if (index == 0) {
    stopMic();
    app_.setMicDeviceName(QString());
    return;
  }
  // Remember the choice even when it cannot start right now: it is what the operator wants.
  app_.setMicDeviceName(micNames().at(index));
  startMic(index);
}

void AudioController::startSavedMic() {
  if (app_.micDeviceName().isEmpty() || !app_.sendsAudio() || !micAvailable()) return;
  if (!app_.audioAsio()) refreshMics();
  const int index = static_cast<int>(micNames().indexOf(app_.micDeviceName()));
  if (index >= 1) {
    startMic(index);
    return;
  }
  // With ASIO the inputs appear once the output device runs; that start calls this again.
  if (app_.audioAsio() && (asio_ == nullptr || !asio_->running())) return;
  micProblem_ = T("前回の入力「%1」が見つかりません").arg(app_.micDeviceName());
  emit changed();
}

void AudioController::setSender(Sender sender) { sender_ = std::move(sender); }

int AudioController::pumpOnce() {
  constexpr std::size_t kBlock = 480;  // 10 ms
  float left[kBlock], right[kBlock];
  std::int16_t block[kBlock * 2];
  int blocks = 0;
  while (feed_.available() >= kBlock) {
    const bool stereo = stereo_.load(std::memory_order_relaxed);
    const std::size_t frames = feed_.readFloat(left, right, kBlock);
    float* const both[2] = {left, right};
    if (frames > 0) micEffects_.process(both, 2, frames);
    backhaul::MicFeed::toPcm(left, right, frames, stereo, block);
    // When the meeting is not taking sound the block is simply let go, so nothing piles up.
    if (frames > 0 && sender_) sender_(block, frames, stereo ? 2 : 1);
    ++blocks;
  }
  return blocks;
}

void AudioController::pump() {
  while (!pumpStop_.load(std::memory_order_relaxed)) {
    if (pumpOnce() == 0) std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
}

// ---- sound check ----

int AudioController::testChannels() const {
  if (app_.demo_) return static_cast<int>(outputLevels_.size());  // the demo picture has no device
  return deviceIndex_ > 0 ? std::min(app_.audioChannels_, backhaul::AudioMixer::kMaxChannels) : 0;
}

QVariantList AudioController::testOn() const {
  QVariantList on;
  for (int c = 0; c < testChannels(); ++c) on.push_back((testMask_ & (std::uint32_t{1} << c)) != 0);
  return on;
}

QString AudioController::testChannelsText() const {
  QStringList numbers;
  for (int c = 0; c < backhaul::AudioMixer::kMaxChannels; ++c) {
    if ((testMask_ & (std::uint32_t{1} << c)) != 0) numbers.push_back(QString::number(c + 1));
  }
  return numbers.join(QStringLiteral(", "));
}

void AudioController::applyTest(std::uint32_t mask) {
  testMask_ = mask;
  mixer_.tone().setChannels(mask);
  emit testChanged();
}

void AudioController::toggleTest(int channel) {
  if (channel < 0 || channel >= testChannels()) return;
  const std::uint32_t bit = std::uint32_t{1} << channel;
  if (sweepChannel_ >= 0) {  // taking over by hand: the sweep ends, this channel is what was asked for
    sweepTimer_.stop();
    sweepChannel_ = -1;
    applyTest(bit);
    return;
  }
  applyTest(testMask_ ^ bit);
}

void AudioController::stopTest() {
  if (testMask_ == 0 && sweepChannel_ < 0) return;
  sweepTimer_.stop();
  sweepChannel_ = -1;
  applyTest(0);
}

void AudioController::sweepTest() {
  if (testChannels() < 1) return;
  sweepChannel_ = 0;
  sweepTimer_.start();
  applyTest(1);
}

void AudioController::sweepStep() {
  if (sweepChannel_ < 0) return;
  if (sweepChannel_ + 1 >= testChannels()) {
    stopTest();
    return;
  }
  ++sweepChannel_;
  applyTest(std::uint32_t{1} << sweepChannel_);
}

void AudioController::setTestKind(int kind) {
  if (kind < 0 || kind > 1 || kind == testKind_) return;
  testKind_ = kind;
  mixer_.tone().setKind(kind == 1 ? backhaul::TestTone::Kind::Pink : backhaul::TestTone::Kind::Sine);
  emit testChanged();
}

void AudioController::nudgeTestLevel(int direction) {
  const int next = std::clamp(testLevelDb_ + (direction > 0 ? 2 : -2), testLevelMin(), testLevelMax());
  if (next == testLevelDb_) return;
  testLevelDb_ = next;
  mixer_.tone().setLevelDb(static_cast<float>(next));
  emit testChanged();
}

void AudioController::syncSlots() {
  const auto& rows = app_.slotList()->rows();
  for (int i = 0; i < kSources; ++i) {
    if (i < rows.size()) {
      mixer_.setGainDb(i, static_cast<float>(rows[i].gainDb));
      mixer_.setDelayMs(i, rows[i].delayMs);
      mixer_.setChannels(i, rows[i].channels);
      mixer_.setHeld(i, rows[i].held);
      mixer_.setAutoLevel(i, rows[i].autoLevel, static_cast<float>(rows[i].autoTargetDb));
    } else {
      mixer_.setChannels(i, 0);
      mixer_.setAutoLevel(i, false, static_cast<float>(backhaul::AutoLevel::kDefaultTargetDb));
    }
  }
}

bool AudioController::canPickRecordFolder() const { return canPickFiles(); }

bool AudioController::anyRecording() const {
  for (int i = 0; i < kSources; ++i) {
    if (recorder_.recording(i)) return true;
  }
  return false;
}

void AudioController::setRecordLine(int row, bool on, const QString& text, bool failed) {
  if (row < 0 || row >= recordOn_.size()) return;
  if (recordOn_[row].toBool() == on && recordTexts_[row] == text && recordFailed_[row].toBool() == failed) return;
  recordOn_[row] = on;
  recordTexts_[row] = text;
  recordFailed_[row] = failed;
  emit recordChanged();
}

QString AudioController::recordProblemText(const backhaul::RecordProblem& p) const {
  const QString detail = QString::fromStdString(p.detail);
  switch (p.kind) {
    case backhaul::RecordProblem::Kind::DiskFull:
      return T("録音を止めました：保存先の空きがありません。ここまでの録音は残っています");
    case backhaul::RecordProblem::Kind::WriteFailed:
      return T("録音を止めました：書き込めませんでした（%1）。ここまでの録音は残っています").arg(detail);
    case backhaul::RecordProblem::Kind::CannotOpen:
      break;
  }
  return T("録音を始められません：ファイルを作れませんでした（%1）").arg(detail);
}

void AudioController::setRecording(int row, bool on) {
  const auto& rows = app_.slotList()->rows();
  if (row < 0 || row >= rows.size() || row >= kSources) return;
  if (!on) {
    recorder_.stop(row);
    setRecordLine(row, false, QString(), false);
    pollRecording();  // a problem while closing the file is shown at once
    return;
  }
  if (recorder_.recording(row)) return;
  const QString folder = app_.recordFolder();
  if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
    setRecordLine(row, false,
                  folder.isEmpty() ? T("保存先のフォルダが選ばれていません（設定の「音」で選びます）")
                                   : T("保存先のフォルダが見つかりません（設定の「音」で選び直します）"),
                  true);
    return;
  }
  const QString stamp = QDateTime::fromMSecsSinceEpoch(nowMs()).toString(QStringLiteral("yyyyMMdd-HHmmss"));
  // A file of that name is never replaced: asking again within the same second gets "-2", "-3"...
  QString path;
  for (int attempt = 1; attempt < 100; ++attempt) {
    const QString name = QString::fromStdString(backhaul::recordingFileName(
        (attempt == 1 ? stamp : stamp + QStringLiteral("-") + QString::number(attempt)).toStdString(), rows[row].number.toStdString(),
        rows[row].label.toStdString()));
    path = QDir(folder).filePath(name);
    if (!QFileInfo::exists(path)) break;
  }
  backhaul::RecordProblem problem;
  if (!recorder_.start(row, QDir::toNativeSeparators(path).toUtf8().toStdString(), &problem)) {
    setRecordLine(row, false, recordProblemText(problem), true);
    return;
  }
  setRecordLine(row, true, T("録音中　%1").arg(QStringLiteral("00:00:00")), false);
}

void AudioController::stopRecordings() {
  recorder_.stopAll();
  pollRecording();
  for (int i = 0; i < kSources; ++i) {
    if (recordOn_[i].toBool()) setRecordLine(i, false, QString(), false);
  }
}

void AudioController::chooseRecordFolder() {
  if (anyRecording()) return;  // files are being written there
  const QString folder = pickFolder(T("録音の保存先を選ぶ"));
  if (!folder.isEmpty()) app_.setRecordFolder(QDir::toNativeSeparators(folder));
}

void AudioController::pollRecording() {
  for (const backhaul::RecordProblem& p : recorder_.takeProblems()) {
    setRecordLine(p.source, false, recordProblemText(p), true);
  }
  for (int i = 0; i < kSources; ++i) {
    if (!recorder_.recording(i)) {
      if (recordOn_[i].toBool()) setRecordLine(i, false, QString(), false);  // ended without a report
      continue;
    }
    const backhaul::RecordStatus st = recorder_.status(i);
    const int total = static_cast<int>(st.seconds);
    QString time = QStringLiteral("%1:%2:%3")
                       .arg(total / 3600, 2, 10, QLatin1Char('0'))
                       .arg(total / 60 % 60, 2, 10, QLatin1Char('0'))
                       .arg(total % 60, 2, 10, QLatin1Char('0'));
    QString text = T("録音中　%1").arg(time);
    // Writing fell behind and some sound was lost: said, never hidden.
    if (st.droppedFrames > 0) text += T("　音が欠けた所があります");
    setRecordLine(i, true, text, st.droppedFrames > 0);
  }
}

void AudioController::tick() {
  if (app_.demo_) return;  // made-up levels stay as they are
  pollRecording();
  // Meters: a quick rise and a slower fall, on a scale where 1.0 is full level and 0 is -60 dB.
  const auto& rows = app_.slotList()->rows();
  for (int i = 0; i < rows.size() && i < kSources; ++i) {
    const float peak = mixer_.takePeak(i);
    emit slotPeak(i, peak);
    const double db = peak > 0.0f ? 20.0 * std::log10(static_cast<double>(peak)) : -120.0;
    const double shown = std::clamp((db + 60.0) / 60.0, 0.0, 1.0);
    const double level = std::max(shown, rows[i].level - 0.08);
    if (std::fabs(level - rows[i].level) > 0.004) app_.slotList()->setLevel(i, level);
  }
  auto shownLevel = [](float peak, double before) {
    const double db = peak > 0.0f ? 20.0 * std::log10(static_cast<double>(peak)) : -120.0;
    return std::max(std::clamp((db + 60.0) / 60.0, 0.0, 1.0), before - 0.08);
  };
  const int outputs = deviceIndex_ > 0 ? std::min(app_.audioChannels_, backhaul::AudioMixer::kMaxChannels) : 0;
  QVariantList out, limited;
  bool moved = outputs != outputLevels_.size();
  for (int c = 0; c < outputs; ++c) {
    const double before = c < outputLevels_.size() ? outputLevels_[c].toDouble() : 0.0;
    const double level = shownLevel(mixer_.takeOutputPeak(c), before);
    moved = moved || std::fabs(level - before) > 0.004;
    out.push_back(level);
    // The sign stays for a second after the last time, so that a short peak is seen.
    if (mixer_.limiter().takeActed(c)) limitedTicks_[c] = 10;
    else if (limitedTicks_[c] > 0) --limitedTicks_[c];
    const bool on = limitedTicks_[c] > 0;
    moved = moved || c >= outputLimited_.size() || outputLimited_[c].toBool() != on;
    limited.push_back(on);
  }
  QVariantList mic;
  for (int side = 0; side < 2; ++side) {
    const double before = micLevels_[side].toDouble();
    const double level = micIndex_ > 0 ? shownLevel(feed_.takePeak(side), before) : 0.0;
    moved = moved || std::fabs(level - before) > 0.004;
    mic.push_back(level);
  }
  if (moved) {
    outputLevels_ = out;
    outputLimited_ = limited;
    micLevels_ = mic;
    emit levelsChanged();
  }
  watchDevices();
}

// Everything found that is not the main device; a chosen spare that is unplugged stays in
// the list so that the choice remains visible.
QStringList AudioController::spareNames() const {
  QStringList names{T("なし")};
  for (const backhaul::AudioDevice& d : devices_) {
    const QString name = QString::fromStdString(d.name);
    if (name != app_.audioDeviceName_) names.push_back(name);
  }
  if (!app_.spareDeviceName().isEmpty() && !names.contains(app_.spareDeviceName())) names.push_back(app_.spareDeviceName());
  return names;
}

int AudioController::spareIndex() const {
  return app_.spareDeviceName().isEmpty() ? 0 : std::max(0, static_cast<int>(spareNames().indexOf(app_.spareDeviceName())));
}

qint64 AudioController::nowMs() const { return clock_ ? clock_() : QDateTime::currentMSecsSinceEpoch(); }

bool AudioController::spareThere() const {
  if (active() == nullptr || app_.spareDeviceName().isEmpty()) return false;
  for (const backhaul::AudioDevice& d : active()->devices()) {
    if (QString::fromStdString(d.name) == app_.spareDeviceName()) return true;
  }
  return false;
}

void AudioController::chooseSpare(int index) {
  const QStringList names = spareNames();
  if (index < 0 || index >= names.size()) return;
  app_.setSpareDeviceName(index == 0 ? QString() : names.at(index));
  emit changed();
}

void AudioController::returnToMain() {
  if (!onSpare_ || active() == nullptr) return;
  stopTest();
  if (app_.audioAsio()) stopMic();
  active()->stop();
  deviceIndex_ = 0;
  onSpare_ = mainBack_ = false;
  outputGoneAtMs_ = nowMs();  // the three seconds for the main device start again
  app_.audioOk_ = false;
  problem_.clear();
  app_.notifyChanged();
  emit changed();
  watchDevices(true);  // the main device, if it is there
}

// The operator's choice stands while its name is kept: "no output" and "not used" clear it.
bool AudioController::outputSeeking() const {
  return active() != nullptr && deviceIndex_ == 0 && wantsOutput() && !app_.audioDeviceName_.isEmpty();
}

bool AudioController::micSeeking() const {
  if (micIndex_ != 0 || !app_.sendsAudio() || !micAvailable() || app_.micDeviceName().isEmpty()) return false;
  // ASIO inputs belong to the output device: there is nothing to look for until it runs.
  return !app_.audioAsio() || (asio_ != nullptr && asio_->running());
}

void AudioController::watchDevices(bool lookNow) {
  // An output is running: whatever was counted towards "the main device is gone" is over.
  if (deviceIndex_ > 0) outputGoneAtMs_ = -1;
  // A recording device can disappear on its own.
  if (micIndex_ > 0 && !app_.audioAsio() && input_ != nullptr && !input_->running()) {
    micIndex_ = 0;
    micProblem_ = T("入力の機器が止まりました。同じ機器を探しています");
    emit changed();
  }
  // So can the output device (unplugged, driver restarted, settings changed in its panel).
  if (active() != nullptr && deviceIndex_ > 0 && !active()->running()) {
    stopTest();
    if (app_.audioAsio()) stopMic();  // its inputs went with it; they come back with it
    deviceIndex_ = 0;
    onSpare_ = mainBack_ = false;  // the spare went too: both are looked for, the main one first
    // Its rate changed (the desk or the clock was set otherwise): opened again at the new rate.
    const int was = app_.audioSampleRate_, now = active()->changedRate();
    problem_ = now > 0 && was > 0 && now != was
                   ? T("機器の周波数が変わりました（%1 → %2）。新しい周波数で開き直しています。")
                         .arg(QString::fromStdString(backhaul::rateLabel(was)), QString::fromStdString(backhaul::rateLabel(now)))
                   : T("音声の機器が止まりました。同じ機器を探しています");
    app_.audioOk_ = false;
    app_.notifyChanged();
    emit changed();
  }

  const bool output = outputSeeking(), mic = micSeeking();
  if (output && !outputSought_.isValid()) outputSought_.start();
  if (!output) outputSought_.invalidate();
  if (output && outputGoneAtMs_ < 0) outputGoneAtMs_ = nowMs();
  if (!output) outputGoneAtMs_ = -1;
  if (mic && !micSought_.isValid()) micSought_.start();
  if (!mic) micSought_.invalidate();
  const int seconds = output || mic ? outputSeekSeconds() + micSeekSeconds() : -1;
  if (seconds != shownSeekSeconds_) {
    shownSeekSeconds_ = seconds;
    emit seekChanged();
  }
  if (!output && !mic && !onSpare_) return;
  if (!lookNow && lastLook_.isValid() && lastLook_.elapsed() < qint64{1000} * backhaul::kDeviceSeekSeconds) return;
  lastLook_.start();

  // On the spare: say when the main device is back. Going back is the operator's decision
  // (it interrupts the sound once more).
  if (onSpare_ && active() != nullptr) {
    bool back = false;
    for (const backhaul::AudioDevice& d : active()->devices()) back = back || QString::fromStdString(d.name) == app_.audioDeviceName_;
    if (back != mainBack_) {
      mainBack_ = back;
      emit changed();
    }
  }

  // Looked for quietly: the lists on the screen change only when the device is there.
  if (output) {
    const std::vector<backhaul::AudioDevice> found = active()->devices();
    int mainAt = -1, spareAt = -1;
    for (std::size_t i = 0; i < found.size(); ++i) {
      const QString name = QString::fromStdString(found[i].name);
      if (name == app_.audioDeviceName_ && mainAt < 0) mainAt = static_cast<int>(i);
      if (!app_.spareDeviceName().isEmpty() && name == app_.spareDeviceName() && spareAt < 0) spareAt = static_cast<int>(i);
    }
    const backhaul::OutputPick pick = backhaul::pickOutput(mainAt >= 0, spareAt >= 0, outputGoneAtMs_ >= 0 ? nowMs() - outputGoneAtMs_ : 0);
    if (pick != backhaul::OutputPick::None) {
      const bool spare = pick == backhaul::OutputPick::Spare;
      devices_ = found;
      const QString before = problem_;
      if (startDevice((spare ? spareAt : mainAt) + 1)) {
        onSpare_ = spare;
        mainBack_ = false;
        if (spare) problem_ = T("予備の機器で出力しています（主の機器：%1）").arg(app_.audioDeviceName_);
      } else if (!rateRefused_) {
        problem_ = before;  // there, but not ready yet: the next look tries again
      }  // at a rate that cannot be used, that is said; it is tried again until the rate is back
      emit changed();
    }
  }
  if (micSeeking()) {
    bool there = false;
    if (app_.audioAsio()) {
      there = micNames().indexOf(app_.micDeviceName()) >= 1;
    } else {
      for (const backhaul::AudioDevice& d : input_->devices()) there = there || QString::fromStdString(d.name) == app_.micDeviceName();
    }
    if (there) {
      const QString before = micProblem_;
      startSavedMic();
      if (micIndex_ == 0) micProblem_ = before;
      emit changed();
    }
  }
}
