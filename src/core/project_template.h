// Starting points for a new project: a lecture, a conference, a stream. Each is only a
// set of first values for things a project already has (the role, the slots, how the
// pictures go out); there is nothing in a template that a project could not hold.
// Plain C++ without Qt or Zoom, so that it is tested on every system. Turning one into
// a project is done by the app (ProjectController), which keeps what belongs to this PC.
#pragma once

#include <string_view>
#include <vector>

#include "core/role.h"

namespace backhaul {

// What a slot is called when it is made. The app turns this into the words of the
// current language (and numbers the people 1, 2, ...).
enum class TemplateLabel { Presenter, Slide };

struct TemplateSlot {
  bool share = false;         // the shared screen, not a person
  TemplateLabel label = TemplateLabel::Presenter;
  bool freezeOnLoss = true;   // keep the last picture when the line drops (else: the name card)
  bool cropTo169 = true;      // shared screens only
};

struct ProjectTemplate {
  std::string_view id;        // "lecture", "congress", "stream": the name in the menu is "file.new" + id
  Role role = Role::All;
  bool grid = false;          // all pictures together on one monitor (2 x 2), not one monitor each
  bool twoShotFill = true;    // two-shot role only: the same values as the project holds
  bool twoShotSolo = false;
  bool twoShotSwapped = false;
  std::vector<TemplateSlot> entries;  // people first, then the shared screens
};

// In the order of the menu.
const std::vector<ProjectTemplate>& projectTemplates();
// nullptr for an id that is not a template.
const ProjectTemplate* findProjectTemplate(std::string_view id);

}  // namespace backhaul
