#include "core/project_template.h"

namespace backhaul {

namespace {

TemplateSlot person(bool freezeOnLoss) {
  TemplateSlot s;
  s.freezeOnLoss = freezeOnLoss;
  return s;
}

TemplateSlot slide() {
  TemplateSlot s;
  s.share = true;
  s.label = TemplateLabel::Slide;
  return s;
}

std::vector<TemplateSlot> people(int count, bool freezeOnLoss) {
  return std::vector<TemplateSlot>(static_cast<std::size_t>(count), person(freezeOnLoss));
}

std::vector<TemplateSlot> withSlide(std::vector<TemplateSlot> list) {
  list.push_back(slide());
  return list;
}

std::vector<ProjectTemplate> make() {
  std::vector<ProjectTemplate> all;
  {  // A lecture: a few speakers, one monitor for each, and the slides.
    ProjectTemplate t;
    t.id = "lecture";
    t.role = Role::All;
    t.grid = false;
    t.entries = withSlide(people(3, true));
    all.push_back(std::move(t));
  }
  {  // A conference: many speakers shown together, 2 x 2 on one monitor, and the slides.
    ProjectTemplate t;
    t.id = "congress";
    t.role = Role::All;
    t.grid = true;
    t.entries = withSlide(people(8, false));
    all.push_back(std::move(t));
  }
  {  // A stream: two people side by side in one picture, and the shared screen.
    ProjectTemplate t;
    t.id = "stream";
    t.role = Role::TwoShot;
    t.grid = false;
    t.twoShotFill = true;
    t.twoShotSolo = true;  // when one of the two is not there, the other takes the whole picture
    t.entries = withSlide(people(2, true));
    all.push_back(std::move(t));
  }
  return all;
}

}  // namespace

const std::vector<ProjectTemplate>& projectTemplates() {
  static const std::vector<ProjectTemplate> all = make();
  return all;
}

const ProjectTemplate* findProjectTemplate(std::string_view id) {
  for (const ProjectTemplate& t : projectTemplates()) {
    if (t.id == id) return &t;
  }
  return nullptr;
}

}  // namespace backhaul
