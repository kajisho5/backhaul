// Everything the operator screen shows, in one place. The screen only reads this
// and sends requests back through the invokable functions.
#pragma once

#include <QJsonObject>
#include "dictionary_translator.h"
#include <QMap>
#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>

#include "core/channel_profile.h"
#include "core/display_rate.h"
#include "core/look.h"
#include "core/role.h"
#include "display_model.h"
#include "participant_model.h"
#include "slot_model.h"

class AppState : public QObject {
  Q_OBJECT
  Q_PROPERTY(SlotModel* slotList READ slotList CONSTANT)
  Q_PROPERTY(ParticipantModel* participants READ participants CONSTANT)
  Q_PROPERTY(DisplayModel* displays READ displays CONSTANT)
  Q_PROPERTY(QStringList outputChoices READ outputChoices NOTIFY changed)
  Q_PROPERTY(QStringList gridChoices READ gridChoices NOTIFY changed)
  Q_PROPERTY(int gridChoice READ gridChoice NOTIFY changed)
  // The venue's frame rate (see core/display_rate.h): 0 not chosen, 1 59.94Hz, 2 60.00Hz,
  // 3 50Hz. The output monitors are checked against it; their rate is never changed from here.
  Q_PROPERTY(int venueRate READ venueRateChoice WRITE setVenueRateChoice NOTIFY changed)
  // The output monitors whose rate is not the venue's: their names, and their rates ("60").
  Q_PROPERTY(QStringList offRateNames READ offRateNames NOTIFY changed)
  Q_PROPERTY(QStringList offRateHz READ offRateHz NOTIFY changed)
  // Some output monitor's rate could only be read as a rounded figure.
  Q_PROPERTY(bool roughRates READ roughRates NOTIFY changed)
  // Whether the Windows display settings can be opened from here (Windows only).
  Q_PROPERTY(bool canOpenDisplaySettings READ canOpenDisplaySettings CONSTANT)
  Q_PROPERTY(QString meetingName MEMBER meetingName_ NOTIFY changed)
  Q_PROPERTY(bool connected MEMBER connected_ NOTIFY changed)
  Q_PROPERTY(QString elapsed MEMBER elapsed_ NOTIFY changed)
  Q_PROPERTY(QString audioDevice READ audioDevice NOTIFY changed)
  Q_PROPERTY(QString audioDeviceName MEMBER audioDeviceName_ NOTIFY changed)
  // The spare output device (same method as the main one); empty when there is none.
  Q_PROPERTY(QString spareDeviceName READ spareDeviceName NOTIFY changed)
  Q_PROPERTY(bool audioAsio READ audioAsio WRITE setAudioAsio NOTIFY changed)
  // Sound sent into the meeting (the sound role): the recording device by name, how the
  // meeting treats it (0 speech, 1 original, 2 music) and whether both sides are sent.
  Q_PROPERTY(QString micDeviceName READ micDeviceName NOTIFY changed)
  Q_PROPERTY(int sendQuality READ sendQuality WRITE setSendQuality NOTIFY changed)
  Q_PROPERTY(bool sendStereo READ sendStereo WRITE setSendStereo NOTIFY changed)
  // The protection of the outputs (see core/output_limiter.h). On unless switched off.
  Q_PROPERTY(bool limitOutputs READ limitOutputs WRITE setLimitOutputs NOTIFY changed)
  // The all-mix: everyone added together, also sent on this output channel (1-based; 0 = not
  // sent, the start). allMixWarning is empty, or says why the choice needs a look (the channel
  // is also assigned to slots, or the device has no such channel).
  Q_PROPERTY(int allMixChannel READ allMixChannel WRITE setAllMixChannel NOTIFY changed)
  Q_PROPERTY(QString allMixWarning READ allMixWarning NOTIFY changed)
  // Where the recordings of single slots are written (see AudioController). Empty until the
  // operator chooses a folder; nothing is recorded before that.
  Q_PROPERTY(QString recordFolder READ recordFolder WRITE setRecordFolder NOTIFY changed)
  Q_PROPERTY(bool sendsAudio READ sendsAudio NOTIFY roleChanged)
  Q_PROPERTY(bool playsAudio READ playsAudio NOTIFY roleChanged)
  // Picture sent into the meeting (the return role): the capture device by name, and
  // whether it goes out as a shared screen instead of as this PC's camera.
  Q_PROPERTY(QString videoDeviceName READ videoDeviceName NOTIFY changed)
  Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
  Q_PROPERTY(bool returnAsShare READ returnAsShare WRITE setReturnAsShare NOTIFY changed)
  Q_PROPERTY(bool returnInAll READ returnInAll WRITE setReturnInAll NOTIFY roleChanged)
  // Whether the program looks for a newer version when it starts.
  Q_PROPERTY(bool checksUpdates READ checksUpdates WRITE setChecksUpdates NOTIFY changed)
  // The show lock: while on, the screen offers nothing that could stop the show by a slip
  // of the hand (settings, role, leaving, devices, assignments). Never saved.
  Q_PROPERTY(bool locked READ locked WRITE setLocked NOTIFY changed)
  // Colour bars with the slot's name on every picture output, for lining up the switcher.
  // Never kept: a restart always comes back with the pictures.
  Q_PROPERTY(bool testPicture READ testPicture WRITE setTestPicture NOTIFY changed)
  // Whether this PC joins the meeting again by itself after the line dropped.
  Q_PROPERTY(bool rejoins READ rejoins WRITE setRejoins NOTIFY changed)
  Q_PROPERTY(bool tellsArrivals READ tellsArrivals WRITE setTellsArrivals NOTIFY changed)  // a short notice when someone comes into a slot
  Q_PROPERTY(bool sendsVideo READ sendsVideo NOTIFY roleChanged)
  Q_PROPERTY(bool receivesVideo READ receivesVideo NOTIFY roleChanged)
  Q_PROPERTY(int audioChannels MEMBER audioChannels_ NOTIFY changed)
  // One entry per output channel up to the device's count; empty = no name.
  Q_PROPERTY(QStringList channelNames READ channelNames NOTIFY changed)
  Q_PROPERTY(int audioSampleRate MEMBER audioSampleRate_ NOTIFY changed)
  Q_PROPERTY(QString meetingId READ meetingId WRITE setMeetingId NOTIFY changed)
  Q_PROPERTY(QString joinName READ joinName WRITE setJoinName NOTIFY changed)
  Q_PROPERTY(bool qualityAuto READ qualityAuto WRITE setQualityAuto NOTIFY changed)
  Q_PROPERTY(bool cropSlides READ cropSlides WRITE setCropSlides NOTIFY changed)
  // An arrow over the slide output where the sharer's pointer is. Off unless chosen; cannot be
  // changed while locked.
  Q_PROPERTY(bool shareCursor READ shareCursor WRITE setShareCursor NOTIFY changed)
  // Shown on the slide output while nobody has shared yet; empty means plain black.
  Q_PROPERTY(QString standbyText READ standbyText WRITE setStandbyText NOTIFY changed)
  Q_PROPERTY(bool canAddSlot READ canAddSlot NOTIFY changed)
  Q_PROPERTY(bool savesSettings MEMBER savesSettings_ NOTIFY changed)
  Q_PROPERTY(QString notice MEMBER notice_ NOTIFY changed)
  Q_PROPERTY(bool audioOk MEMBER audioOk_ NOTIFY changed)
  Q_PROPERTY(bool returnVideoOk MEMBER returnVideoOk_ NOTIFY changed)
  Q_PROPERTY(bool returnAudioOk MEMBER returnAudioOk_ NOTIFY changed)
  Q_PROPERTY(bool gridMode READ gridMode WRITE setGridMode NOTIFY changed)
  Q_PROPERTY(bool demo MEMBER demo_ NOTIFY changed)
  Q_PROPERTY(int selected READ selected WRITE setSelected NOTIFY selectedChanged)
  Q_PROPERTY(int participantCount READ participantCount NOTIFY changed)
  Q_PROPERTY(int returnRow READ returnRow NOTIFY changed)
  // What this PC is used for: "" (not chosen yet), "all", "camera" or "twoshot".
  Q_PROPERTY(QString role READ role WRITE setRole NOTIFY roleChanged)
  Q_PROPERTY(bool handlesAudio READ handlesAudio NOTIFY roleChanged)
  // Single-output roles: the slot row whose picture goes out (the first person, or the slide).
  Q_PROPERTY(int roleRow READ roleRow NOTIFY changed)
  // Single-output roles: the monitor the role's picture goes to (0 = none).
  Q_PROPERTY(QStringList roleOutputChoices READ gridChoices NOTIFY changed)
  Q_PROPERTY(int roleOutputChoice READ roleOutputChoice NOTIFY changed)
  // Two-shot: slot rows shown left and right, how they are fitted, and which halves are drawn.
  Q_PROPERTY(int twoShotLeft READ twoShotLeft NOTIFY changed)
  Q_PROPERTY(int twoShotRight READ twoShotRight NOTIFY changed)
  Q_PROPERTY(bool twoShotFill READ twoShotFill WRITE setTwoShotFill NOTIFY changed)
  Q_PROPERTY(bool twoShotSolo READ twoShotSolo WRITE setTwoShotSolo NOTIFY changed)
  // For the two pickers: entry 0 is "nobody", then everyone in the meeting except this PC.
  Q_PROPERTY(QStringList pickNames READ pickNames NOTIFY changed)
  Q_PROPERTY(int twoShotLeftPick READ twoShotLeftPick NOTIFY changed)
  Q_PROPERTY(int twoShotRightPick READ twoShotRightPick NOTIFY changed)
  Q_PROPERTY(int twoShotSplit READ twoShotSplit NOTIFY changed)  // 0 both, 1 left only, 2 right only
  // How the screen looks: text size ("standard", "large" or "xlarge"), the high-contrast
  // colours, and big buttons. They change the operator screen only, never an output picture.
  Q_PROPERTY(QString textSize READ textSize WRITE setTextSize NOTIFY changed)
  Q_PROPERTY(double textScale READ textScale NOTIFY changed)
  Q_PROPERTY(bool highContrast READ highContrast WRITE setHighContrast NOTIFY changed)
  Q_PROPERTY(bool touchMode READ touchMode WRITE setTouchMode NOTIFY changed)
  // The number and name shown over the outputs for a few seconds (see flashTags).
  Q_PROPERTY(bool tagsVisible READ tagsVisible NOTIFY changed)
  Q_PROPERTY(QString sansFamily READ sansFamily CONSTANT)
  Q_PROPERTY(QString monoFamily READ monoFamily CONSTANT)

 public:
  explicit AppState(QObject* parent = nullptr);

  SlotModel* slotList() { return &slots_; }
  ParticipantModel* participants() { return &participants_; }
  DisplayModel* displays() { return &displays_; }

  bool gridMode() const { return gridMode_; }
  void setGridMode(bool on);
  int selected() const { return selected_; }
  void setSelected(int row);
  int participantCount() const { return static_cast<int>(participants_.rows().size()); }
  int returnRow() const { return slots_.shareCount(); }
  QString sansFamily() const { return sans_; }
  // "device (method)" for the top bar; empty when no device is chosen.
  QString audioDevice() const;
  bool audioAsio() const { return audioAsio_; }
  void setAudioAsio(bool asio);
  void setAudioDeviceName(const QString& name);
  QString spareDeviceName() const { return spareDeviceName_; }
  void setSpareDeviceName(const QString& name);
  QString micDeviceName() const { return micDeviceName_; }
  void setMicDeviceName(const QString& name);
  int sendQuality() const { return sendQuality_; }
  void setSendQuality(int quality);
  // Stereo needs "original" or "music": with speech processing the meeting sends one side only.
  bool sendStereo() const { return sendStereo_ && sendQuality_ != 0; }
  bool limitOutputs() const { return limitOutputs_; }
  int allMixChannel() const { return allMixChannel_; }
  void setAllMixChannel(int channel);  // outside 0..32 changes nothing
  QString allMixWarning() const;
  QStringList channelNames() const;
  QString textSize() const { return QString::fromLatin1(backhaul::textSizeKey(textSize_)); }
  void setTextSize(const QString& key);  // an unknown word changes nothing
  double textScale() const { return backhaul::textScale(textSize_); }
  bool highContrast() const { return highContrast_; }
  void setHighContrast(bool on);
  bool touchMode() const { return touchMode_; }
  void setTouchMode(bool on);
  bool tagsVisible() const { return tagTimer_.isActive(); }
  // Shows each output's number and name for backhaul::kTagFlashMs, then takes them away.
  // Nothing happens while the show lock is on, so that a stray key never marks the
  // programme picture during a show.
  Q_INVOKABLE void flashTags();
  bool testPicture() const { return testPicture_; }
  void setTestPicture(bool on);
  void setLimitOutputs(bool on);
  QString recordFolder() const { return recordFolder_; }
  void setRecordFolder(const QString& folder);
  void setSendStereo(bool stereo);
  bool sendsAudio() const { return backhaul::sendsAudio(role_, returnInAll_); }
  bool playsAudio() const { return backhaul::playsAudio(role_); }
  bool sendsVideo() const { return backhaul::sendsVideo(role_, returnInAll_); }
  bool receivesAnything() const { return backhaul::receivesAnything(role_); }
  QString videoDeviceName() const { return videoDeviceName_; }
  void setVideoDeviceName(const QString& name);
  // "en" (the default) or "ja". The texts in the code are Japanese; main.cpp installs the
  // English dictionary while this says "en".
  QString language() const { return language_; }
  void setLanguage(const QString& language);
  bool returnAsShare() const { return returnAsShare_; }
  void setReturnAsShare(bool share);
  // "Send the return from the all-in-one PC too". Off unless the owner switched it on, so
  // that devices remembered from another role never start sending by themselves.
  bool returnInAll() const { return returnInAll_; }
  void setReturnInAll(bool on);
  bool checksUpdates() const { return checksUpdates_; }
  // Remote control by OSC (see osc_controller.h): the port and the PCs allowed to send.
  // Whether it is switched on is never kept; the password is kept apart, not here.
  static constexpr int kDefaultOscPort = 9000;
  static constexpr int kMaxOscAllowLength = 400;
  int oscPort() const { return oscPort_; }
  void setOscPort(int port);  // 1024..65535; anything else is ignored
  QString oscAllow() const { return oscAllow_; }
  void setOscAllow(const QString& text);
  bool locked() const { return locked_; }
  void setLocked(bool on);
  // The monitors chosen as outputs for this PC's role: how many, and how many of them
  // are not connected right now.
  void outputMonitors(int* chosen, int* missing) const;
  bool rejoins() const { return rejoins_; }
  void setRejoins(bool on);
  bool tellsArrivals() const { return tellsArrivals_; }
  void setTellsArrivals(bool on);
  void setChecksUpdates(bool on);
  bool receivesVideo() const { return backhaul::receivesVideo(role_); }
  // Slides that are not 16:9: true cuts them to 16:9, false shows all with black bars.
  bool cropSlides() const;
  void setCropSlides(bool crop);
  bool shareCursor() const;
  void setShareCursor(bool on);
  QString standbyText() const { return standbyText_; }
  // The plug-in rows and their settings, kept as the plug-in part of the program wrote them.
  QJsonObject pluginSettings() const { return pluginSettings_; }
  void setPluginSettings(const QJsonObject& plugins);
  void setStandbyText(const QString& text);
  static constexpr int kMaxStandbyLength = 24;
  bool canAddSlot() const;
  // Zoom page. The meeting ID is kept as typed; "auto" picks the largest picture size
  // the number of people allows, otherwise 720p at most.
  QString meetingId() const { return meetingId_; }
  void setMeetingId(const QString& text);
  QString joinName() const { return joinName_; }
  void setJoinName(const QString& text);
  bool qualityAuto() const { return qualityAuto_; }
  void setQualityAuto(bool on);
  QStringList slotNumbers() const;
  QString monoFamily() const { return mono_; }

  QString role() const { return QString::fromLatin1(backhaul::keyOf(role_)); }
  // Unknown names are ignored. A two-shot needs two person slots: one is added when there is only one.
  void setRole(const QString& key);
  backhaul::Role roleValue() const { return role_; }
  bool handlesAudio() const { return backhaul::handlesAudio(role_); }
  // Whether the current role uses this slot row.
  bool slotActive(int row) const;
  int roleRow() const;
  // Row of the slide slot, -1 when there is none.
  int shareRow() const;
  int roleOutputChoice() const;
  int twoShotLeft() const { return twoShotSwapped_ ? 1 : 0; }
  int twoShotRight() const { return twoShotSwapped_ ? 0 : 1; }
  bool twoShotFill() const { return twoShotFill_; }
  void setTwoShotFill(bool fill);
  bool twoShotSolo() const { return twoShotSolo_; }
  void setTwoShotSolo(bool solo);
  int twoShotSplit() const { return twoShotSplit_; }

  // Puts participant `participantRow` into slot `slotRow` (replacing whoever was there).
  Q_INVOKABLE void assignTo(int slotRow, int participantRow);
  // `choice` 0 means none; choice n is the n-th monitor that can be an output.
  Q_INVOKABLE void setRoleOutputChoice(int choice);
  Q_INVOKABLE void swapTwoShot();
  QStringList pickNames() const;
  int twoShotLeftPick() const { return pickOfSlot(twoShotLeft()); }
  int twoShotRightPick() const { return pickOfSlot(twoShotRight()); }
  // `pick` is an index into pickNames(); 0 empties the slot.
  Q_INVOKABLE void pickForSlot(int slotRow, int pick);

  // Level steps of 0.5 dB within -60..+12 dB; delay steps of 10 ms within 0..2000 ms.
  Q_INVOKABLE void nudgeGain(int row, int steps);
  Q_INVOKABLE void nudgeDelay(int row, int steps);
  // How long a person's picture is held back (10 ms a step, 0 to 500). A slide takes none.
  Q_INVOKABLE void nudgeVideoDelay(int row, int steps);
  Q_INVOKABLE void setFreezeOnLoss(int row, bool freeze);
  // What a person slot shows when its line drops: 0 = hold the last picture, 1 = name card,
  // 2 = the chosen image. Asking for 2 without a usable image opens the window to choose one,
  // and changes nothing when none is chosen.
  Q_INVOKABLE void setLossPolicy(int row, int policy);
  // Opens the window to choose the stand-in image (not while the show lock is on).
  Q_INVOKABLE void chooseLossImage(int row);
  // How the stand-in image is asked for. The program uses the system file window; a test gives its own so no window opens.
  void setImagePicker(std::function<QString()> picker) { imagePicker_ = std::move(picker); }
  // Takes the picture at `path` as the slot's stand-in; the policy is left as it is.
  Q_INVOKABLE void setLossImage(int row, const QString& path);
  // Forgets the chosen image; a slot that was set to show it goes back to the name card.
  Q_INVOKABLE void removeLossImage(int row);
  // Looks at the files again (they may have been moved since): how many slots are set to
  // show an image, and how many of those cannot show it right now.
  void lossImageCounts(int* chosen, int* missing);
  // Keeps a slot's sound from going out, or lets it out again.
  Q_INVOKABLE void setHeld(int row, bool held);
  // Turns a slot's picture a quarter before it is shown: 0 = as it comes, 1 = right, 2 = left
  // (a phone held upright, shown on a wide output). Anything else changes nothing. Like the
  // items above, it is allowed while the show lock is on.
  Q_INVOKABLE void setRotation(int row, int rotation);
  // Automatic level of a slot's sound: off unless switched on; the target moves in steps of
  // 1 dB within -30..-10 dBFS. The same rule as the level above: allowed while the show lock is on.
  Q_INVOKABLE void setAutoLevel(int row, bool on);
  // Picture brightness / contrast of one slot, a few percent per step, kept within a narrow range.
  Q_INVOKABLE void nudgeBrightness(int row, int steps);
  Q_INVOKABLE void nudgeContrast(int row, int steps);
  Q_INVOKABLE void nudgeAutoTarget(int row, int steps);
  // Puts participant `participantRow` into the selected slot (replacing whoever was there).
  Q_INVOKABLE void assignToSelected(int participantRow);
  // Settings screen. Channels are 1-based and limited to the device's channel count.
  Q_INVOKABLE void toggleRoute(int row, int channel);
  // Names for the output channels (1-based). Kept with the output device: another device
  // brings back its own names and assignments, or none when it was never set up here.
  Q_INVOKABLE void setChannelName(int channel, const QString& name);
  Q_INVOKABLE QString channelName(int channel) const;
  Q_INVOKABLE void setLabel(int row, const QString& text);
  Q_INVOKABLE void setZoomName(int row, const QString& text);
  // Moves a person slot to another place among the person slots (the settings list, by dragging).
  Q_INVOKABLE void moveSlot(int from, int to);
  Q_INVOKABLE void addPersonSlot();
  // Video output page. `choice` 0 means black; choice n shows slot row n-1.
  Q_INVOKABLE void setDisplayChoice(int displayRow, int choice);
  // `choice` 0 means none; choice n is the n-th monitor that can be an output.
  Q_INVOKABLE void setGridChoice(int choice);

  // The monitors this PC has right now. `operatorKey` is the one the operator screen is on.
  struct ScreenInfo {
    QString key, title, mode;
    backhaul::RefreshRate rate;  // not known unless set
  };
  void setScreens(const QVector<ScreenInfo>& screens, const QString& operatorKey);
  // Texts made in C++ for the lists (the monitor table) are written in the language of the moment;
  // call this after the language has been switched so they follow.
  void retranslateTexts() { refreshDisplays(); }
  QStringList outputChoices() const;
  QStringList gridChoices() const;
  int gridChoice() const;
  int venueRateChoice() const { return static_cast<int>(venueRate_); }
  void setVenueRateChoice(int choice);  // outside 0..3, or while the show lock is on, changes nothing
  backhaul::VenueRate venueRate() const { return venueRate_; }
  // "59.94", "60.00" or "50" (empty when not chosen), for the words on the screen.
  QString venueRateText() const;
  QStringList offRateNames() const;
  QStringList offRateHz() const;
  bool roughRates() const;
  // How many monitors showing something are not at the venue's rate (the check before the show).
  int outputsOffRate() const;
  bool canOpenDisplaySettings() const;
  // Opens the page of the Windows settings where the refresh rate is chosen. Says so in the
  // notice when Windows would not open it.
  Q_INVOKABLE void openDisplaySettings();

  // What is kept between runs: slots (names, routes, level, delay, behaviour) and the
  // audio output choice. Nothing about the current meeting.
  QJsonObject settingsJson() const;
  // Replaces the slots and audio choice. Returns false and changes nothing when the
  // object is not a settings object this program understands.
  bool applySettings(const QJsonObject& settings);
  // Four people and one slide, nobody assigned.
  void loadDefaults();

  static constexpr int kMaxPersonSlots = 16;
  static constexpr int kMaxLabelLength = 40;
  static constexpr int kMaxZoomNameLength = 100;
  static constexpr int kMaxImagePathLength = 1024;  // the stand-in image's path as kept in the settings
  static constexpr int kMaxPathLength = 520;

  // Filled by whoever supplies the data (Zoom later, the demo for now).
  QString meetingName_, elapsed_, audioDeviceName_, notice_;
  bool audioAsio_ = false;  // ASIO is not built yet; everything goes out through WASAPI
  // Shown until a device reports its real numbers.
  int audioChannels_ = 8;
  int audioSampleRate_ = 48000;
  bool savesSettings_ = false;
  bool connected_ = false, audioOk_ = false, returnVideoOk_ = false, returnAudioOk_ = false;
  bool demo_ = false;
  void notifyChanged() { emit changed(); }

 signals:
  void languageChanged();
  void changed();
  // Something that settingsJson() covers was changed by the operator.
  void settingsEdited();
  // Someone was put into a slot by hand.
  void assignmentsChanged();
  void selectedChanged();
  // A slot now stands at another place in the list; everything has been renumbered.
  void slotMoved(int from, int to);
  void roleChanged();

 private:
  backhaul::Role role_ = backhaul::Role::Unset;
  QString standbyText_ = QStringLiteral("SLIDE");
  QJsonObject pluginSettings_;
  QString micDeviceName_;
  QString spareDeviceName_;
  int sendQuality_ = 0;
  bool sendStereo_ = false;
  bool limitOutputs_ = true;
  int allMixChannel_ = 0;
  QStringList channelNames_;                  // of the current output device; index 0 = ch 1
  backhaul::ChannelProfileBook profiles_;     // the other devices used before
  QString recordFolder_;
  bool testPicture_ = false;
  backhaul::TextSize textSize_ = backhaul::TextSize::Standard;
  bool highContrast_ = false;
  bool touchMode_ = false;
  QTimer tagTimer_;
  QString videoDeviceName_;
  bool returnAsShare_ = false;
  QString language_ = QStringLiteral("en");
  bool returnInAll_ = false;
  bool checksUpdates_ = true;
  int oscPort_ = kDefaultOscPort;
  QString oscAllow_;
  bool rejoins_ = true;
  bool tellsArrivals_ = false;  // off at first; written to the settings only when on
  bool locked_ = false;
  std::function<QString()> imagePicker_;
  QString roleScreen_;
  bool twoShotSwapped_ = false, twoShotFill_ = true, twoShotSolo_ = false;
  int twoShotSplit_ = 0;
  void refreshTwoShotSplit();
  int pickOfSlot(int slotRow) const;
  QVector<int> pickRows() const;  // participant rows behind pickNames(), without entry 0

  SlotModel slots_;
  ParticipantModel participants_;
  bool gridMode_ = false;
  int selected_ = 0;
  QString sans_, mono_;

  void refreshDisplays();
  QVector<int> outputRows() const;  // display rows that can be an output

  DisplayModel displays_;
  QVector<ScreenInfo> screens_;
  QString operatorKey_;
  // Remembered by monitor name, including monitors that are unplugged right now.
  QMap<QString, int> slotByScreen_;
  QString gridScreen_;
  backhaul::VenueRate venueRate_ = backhaul::VenueRate::Any;
  QString meetingId_;
  QString joinName_ = T("会場（backhaul）");
  bool qualityAuto_ = true;
  void edited(int row);
};
