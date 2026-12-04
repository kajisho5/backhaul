#include "core/preshow_check.h"

#include <algorithm>

namespace backhaul {

std::vector<CheckItem> checkBeforeShow(const ShowFacts& f) {
  using enum CheckLevel;
  using enum CheckReason;
  std::vector<CheckItem> out;

  if (f.netAsked) {
    if (!f.netReachable) {
      out.push_back({CheckId::Internet, Bad, Unreachable});
    } else if (f.netMs >= kSlowLineMs) {
      out.push_back({CheckId::Internet, Warn, Slow});
    } else {
      out.push_back({CheckId::Internet, Ok, Reachable});
    }
  }

  if (f.ownKeys) {
    out.push_back({CheckId::Licence, Ok, OwnKeys});
  } else if (!f.licenceActive) {
    out.push_back({CheckId::Licence, Bad, NoLicence});
  } else if (f.licenceStopped) {
    out.push_back({CheckId::Licence, Bad, LicenceStopped});
  } else if (f.licenceDaysLeft >= 0 && f.licenceDaysLeft <= kLicenceSoonDays) {
    out.push_back({CheckId::Licence, Warn, LicenceEndsSoon});
  } else {
    out.push_back({CheckId::Licence, Ok, LicenceGood});
  }

  // With own keys there is no shared sign-in: the permission is typed by hand when needed.
  if (!f.ownKeys && f.licenceActive) {
    out.push_back(f.zoomSignedIn ? CheckItem{CheckId::ZoomSignIn, Ok, SignedIn} : CheckItem{CheckId::ZoomSignIn, Warn, NotSignedIn});
  }

  out.push_back(f.meetingIdGood ? CheckItem{CheckId::MeetingId, Ok, IdGood} : CheckItem{CheckId::MeetingId, Bad, IdMissing});

  if (f.playsAudio) {
    if (!f.outputChosen) {
      out.push_back({CheckId::AudioOutput, Bad, DeviceNotChosen});
    } else {
      out.push_back(f.outputRunning ? CheckItem{CheckId::AudioOutput, Ok, DeviceRunning} : CheckItem{CheckId::AudioOutput, Bad, DeviceNotRunning});
    }
  }
  // Without a spare the show can go on; with the main device gone it will be silent.
  if (f.playsAudio && f.outputChosen) {
    if (f.onSpare) {
      out.push_back({CheckId::SpareOutput, Warn, SpareInUse});
    } else if (!f.spareChosen) {
      out.push_back({CheckId::SpareOutput, Warn, NoSpare});
    } else {
      out.push_back(f.spareThere ? CheckItem{CheckId::SpareOutput, Ok, SpareReady} : CheckItem{CheckId::SpareOutput, Warn, SpareNotThere});
    }
  }
  if (f.sendsAudio) {
    if (!f.inputChosen) {
      out.push_back({CheckId::AudioInput, Warn, DeviceNotChosen});  // a PC may send a picture only
    } else {
      out.push_back(f.inputRunning ? CheckItem{CheckId::AudioInput, Ok, DeviceRunning} : CheckItem{CheckId::AudioInput, Bad, DeviceNotRunning});
    }
  }

  if (f.showsVideo) {
    if (f.monitorsMissing > 0) {
      out.push_back({CheckId::VideoOutputs, Bad, OutputMissing});
    } else if (f.monitorsChosen == 0) {
      out.push_back({CheckId::VideoOutputs, Warn, NoOutputChosen});
    } else if (f.monitorsOffRate > 0) {
      out.push_back({CheckId::VideoOutputs, Warn, OutputRateDiffers});  // the pictures still go out
    } else {
      out.push_back({CheckId::VideoOutputs, Ok, OutputsGood});
    }
    if (f.lossImagesChosen > 0) {
      out.push_back(f.lossImagesMissing > 0 ? CheckItem{CheckId::LossImage, Warn, LossImagesMissing}
                                            : CheckItem{CheckId::LossImage, Ok, LossImagesGood});
    }
  }

  if (f.power == 1) out.push_back({CheckId::Power, Ok, OnMains});
  if (f.power == 0) out.push_back({CheckId::Power, Warn, OnBattery});

  if (f.notifications == 0) out.push_back({CheckId::Notifications, Ok, NotificationsHeld});
  if (f.notifications == 1) out.push_back({CheckId::Notifications, Warn, NotificationsShown});

  if (f.update == 1) out.push_back({CheckId::Update, Ok, UpToDate});
  if (f.update == 2) out.push_back({CheckId::Update, Warn, NewerWaiting});

  return out;
}

CheckStage stageOf(CheckId id) {
  switch (id) {
    case CheckId::Internet: return CheckStage::Net;
    case CheckId::Licence:
    case CheckId::ZoomSignIn: return CheckStage::Zoom;
    case CheckId::MeetingId: return CheckStage::Meeting;
    case CheckId::LossImage: return CheckStage::Slots;
    case CheckId::VideoOutputs: return CheckStage::Video;
    case CheckId::AudioOutput:
    case CheckId::SpareOutput: return CheckStage::Audio;
    case CheckId::AudioInput: return CheckStage::Return;
    case CheckId::Power:
    case CheckId::Notifications:
    case CheckId::Update: break;
  }
  return CheckStage::Pc;
}

std::vector<CheckItem> inSignalOrder(std::vector<CheckItem> items) {
  std::stable_sort(items.begin(), items.end(),
                   [](const CheckItem& a, const CheckItem& b) { return stageOf(a.id) < stageOf(b.id); });
  return items;
}

}  // namespace backhaul
