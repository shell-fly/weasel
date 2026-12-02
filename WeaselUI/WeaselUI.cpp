#include "WeaselPanel.h"
#include <WeaselUI.h>

namespace weasel {
struct EffectiveCapsLockState {
  LONG enabled;
  LONG initialized;
};

namespace {
constexpr wchar_t kEffectiveCapsLockMapping[] =
    L"Local\\Weasel.EffectiveCapsLock.v1";
constexpr wchar_t kEffectiveCapsLockMutex[] =
    L"Local\\Weasel.EffectiveCapsLock.v1.Mutex";

class EffectiveCapsLock {
 public:
  EffectiveCapsLock() { Open(); }
  ~EffectiveCapsLock() {
    if (state_)
      UnmapViewOfFile(state_);
    if (mapping_)
      CloseHandle(mapping_);
    if (mutex_)
      CloseHandle(mutex_);
  }

  bool enabled() {
    if (!Lock())
      return false;
    const bool value =
        state_ ? InterlockedCompareExchange(&state_->enabled, 0, 0) != 0
               : InterlockedCompareExchange(&fallback_enabled_, 0, 0) != 0;
    Unlock();
    return value;
  }

  void Toggle() {
    if (!Lock())
      return;
    if (state_)
      InterlockedXor(&state_->enabled, 1);
    else
      InterlockedXor(&fallback_enabled_, 1);
    Unlock();
  }

 private:
  bool Lock() {
    if (!mutex_)
      return true;
    const DWORD wait = WaitForSingleObject(mutex_, INFINITE);
    return wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED;
  }

  void Unlock() {
    if (mutex_)
      ReleaseMutex(mutex_);
  }

  void Open() {
    fallback_enabled_ = 0;
    mutex_ = CreateMutexW(nullptr, FALSE, kEffectiveCapsLockMutex);
    if (!mutex_ || !Lock())
      return;

    HANDLE mapping = CreateFileMappingW(
        INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
        sizeof(EffectiveCapsLockState), kEffectiveCapsLockMapping);
    if (mapping) {
      state_ = static_cast<EffectiveCapsLockState*>(
          MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0));
      if (state_) {
        mapping_ = mapping;
        if (InterlockedCompareExchange(&state_->initialized, 1, 0) == 0)
          state_->enabled = 0;
      } else {
        CloseHandle(mapping);
      }
    }
    Unlock();
  }

  EffectiveCapsLockState* state_ = nullptr;
  HANDLE mapping_ = nullptr;
  HANDLE mutex_ = nullptr;
  LONG fallback_enabled_ = 0;
};

EffectiveCapsLock& SharedEffectiveCapsLock() {
  static EffectiveCapsLock state;
  return state;
}
}  // namespace

bool GetEffectiveCapsLock() {
  return SharedEffectiveCapsLock().enabled();
}

void ToggleEffectiveCapsLock() {
  SharedEffectiveCapsLock().Toggle();
}

// ----------------------------------------------------------------------------
class UIImpl {
 public:
  WeaselPanel panel;
  UIImpl(UI& ui) : panel(ui) {}
  ~UIImpl() {}
  bool IsShown() const {
    return panel.IsWindow() && ::IsWindowVisible(panel.hwnd());
  }
  void Refresh() {
    if (!panel.IsWindow())
      return;
    panel.Refresh();
  }
  void RepositionPreview() {
    if (panel.IsWindow())
      panel.RepositionPreview();
  }
  void Show() {
    if (!panel.IsWindow())
      return;
    panel.ShowWindow(SW_SHOWNA);
  }
  void Hide() {
    if (!panel.IsWindow())
      return;
    panel.ShowWindow(SW_HIDE);
  }
  void ShowWithTimeout(size_t millisec) { panel.ShowWithTimeout(millisec); }
  bool IsCountingDown() const { return panel.IsCountingDown(); }
};
// ----------------------------------------------------------------------------
BOOL UI::IsCountingDown() const {
  return pimpl_ && pimpl_->panel.IsCountingDown();
};

UI::UI() : pimpl_(nullptr), in_server_(false) {}

UI::~UI() {
  if (pimpl_)
    Destroy(true);
}
BOOL UI::IsShown() const {
  return pimpl_ && pimpl_->IsShown();
}
// Whether the panel window exists at all. The TSF side needs this to tell
// "no window yet" from "window created but hidden": showing a status tip must
// create the window with the *current* style, and reusing an existing one must
// not rebuild it and lose the position already reported by the app.
BOOL UI::IsWindow() const {
  return pimpl_ && pimpl_->panel.IsWindow();
}
void UI::UpdateInputPosition(RECT const& rc) {
  if (pimpl_ && pimpl_->panel.IsWindow()) {
    pimpl_->panel.MoveTo(rc);
  }
}
void UI::Update(const Context& ctx, const Status& status) {
  if (ctx_ == ctx && status_ == status)
    return;
  ctx_ = ctx;
  status_ = status;
  if (style_.candidate_abbreviate_length > 0) {
    for (auto& c : ctx_.cinfo.candies) {
      if (c.str.length() > (size_t)style_.candidate_abbreviate_length) {
        c.str =
            c.str.substr(0, (size_t)style_.candidate_abbreviate_length - 1) +
            L"..." + c.str.substr(c.str.length() - 1);
      }
    }
  }
  Refresh();
}
void UI::Refresh() {
  if (pimpl_) {
    pimpl_->Refresh();
  }
}
void UI::RepositionPreview() {
  if (pimpl_)
    pimpl_->RepositionPreview();
}
void UI::ShowWithTimeout(size_t millisec) {
  if (pimpl_) {
    pimpl_->ShowWithTimeout(millisec);
  }
}
void UI::Show() {
  if (pimpl_) {
    pimpl_->Show();
  }
}
void UI::Hide() {
  if (pimpl_) {
    pimpl_->Hide();
  }
}
void UI::Destroy(bool full) {
  if (pimpl_) {
    if (pimpl_->panel.IsWindow())
      pimpl_->panel.DestroyWindow();
    if (full) {
      // ensure window resources and shared devices are released
      pimpl_->panel.ReleaseAllResources();
      pimpl_.reset();
    }
  }
}
bool UI::Create(HWND parent, bool preview_mode) {
  if (pimpl_) {
    pimpl_->panel.SetPreviewMode(preview_mode);
    pimpl_->panel.Create(parent, preview_mode);
    return true;
  }
  pimpl_ = std::make_unique<UIImpl>(*this);
  if (!pimpl_)
    return false;
  return pimpl_->panel.Create(parent, preview_mode);
}
bool UI::GetIsReposition() {
  return pimpl_ && pimpl_->panel.GetIsReposition();
}

HWND UI::hwnd() {
  if (pimpl_ && pimpl_->panel.IsWindow())
    return pimpl_->panel.hwnd();
  return nullptr;
}
}  // namespace weasel
