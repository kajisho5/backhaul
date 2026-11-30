#include "file_pick.h"

#ifdef _WIN32
#include <windows.h>

#include <commdlg.h>
#include <shobjidl.h>

namespace {

const wchar_t kProjectFilter[] = L"backhaul project (*.backhaul)\0*.backhaul\0All files (*.*)\0*.*\0";
const wchar_t kCsvFilter[] = L"CSV (*.csv)\0*.csv\0All files (*.*)\0*.*\0";
const wchar_t kImageFilter[] = L"Pictures (*.png;*.jpg;*.jpeg)\0*.png;*.jpg;*.jpeg\0All files (*.*)\0*.*\0";
const wchar_t kTextFilter[] = L"Text (*.txt)\0*.txt\0All files (*.*)\0*.*\0";

QString pick(const QString& title, const QString& suggestedName, bool save, FileKind kind) {
  wchar_t path[4096] = {};
  const std::wstring name = suggestedName.toStdWString();
  if (name.size() < 4000) name.copy(path, name.size());
  const std::wstring caption = title.toStdWString();
  OPENFILENAMEW ask{};
  ask.lStructSize = sizeof(ask);
  ask.hwndOwner = GetActiveWindow();
  ask.lpstrFilter = kind == FileKind::Csv ? kCsvFilter : kind == FileKind::Text ? kTextFilter : kind == FileKind::Image ? kImageFilter : kProjectFilter;
  ask.lpstrFile = path;
  ask.nMaxFile = static_cast<DWORD>(sizeof(path) / sizeof(path[0]));
  ask.lpstrTitle = caption.c_str();
  ask.lpstrDefExt = kind == FileKind::Csv ? L"csv" : kind == FileKind::Text ? L"txt" : L"backhaul";
  ask.Flags = OFN_NOCHANGEDIR | OFN_HIDEREADONLY | (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST);
  const BOOL chosen = save ? GetSaveFileNameW(&ask) : GetOpenFileNameW(&ask);
  return chosen ? QString::fromWCharArray(path) : QString();
}

// The modern folder window (the file window with "pick folders" on). Windows starts COM for
// the program's window thread already; if it is not there the window is simply not shown.
QString pickFolderWindow(const QString& title) {
  IFileDialog* dialog = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))) || dialog == nullptr) return QString();
  QString chosen;
  DWORD options = 0;
  if (SUCCEEDED(dialog->GetOptions(&options))) dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
  const std::wstring caption = title.toStdWString();
  dialog->SetTitle(caption.c_str());
  if (SUCCEEDED(dialog->Show(GetActiveWindow()))) {
    IShellItem* item = nullptr;
    if (SUCCEEDED(dialog->GetResult(&item)) && item != nullptr) {
      PWSTR path = nullptr;
      if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path != nullptr) {
        chosen = QString::fromWCharArray(path);
        CoTaskMemFree(path);
      }
      item->Release();
    }
  }
  dialog->Release();
  return chosen;
}

}  // namespace

bool canPickFiles() { return true; }
QString pickFolder(const QString& title) { return pickFolderWindow(title); }
QString pickSaveFile(const QString& title, const QString& suggestedName, FileKind kind) { return pick(title, suggestedName, true, kind); }
QString pickOpenFile(const QString& title, FileKind kind) { return pick(title, QString(), false, kind); }

#else

bool canPickFiles() { return false; }
QString pickSaveFile(const QString&, const QString&, FileKind) { return QString(); }
QString pickOpenFile(const QString&, FileKind) { return QString(); }
QString pickFolder(const QString&) { return QString(); }

#endif
