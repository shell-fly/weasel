#include "stdafx.h"

#include "WeaselTSF.h"
#include "CandidateList.h"
#include <KeyEvent.h>
#include <math.h>

using namespace std;
using namespace weasel;

CCandidateList::CCandidateList(com_ptr<WeaselTSF> pTextService)
    : _ui(make_unique<UI>()), _tsf(pTextService), _pbShow(TRUE) {
  _cRef = 1;
}

CCandidateList::~CCandidateList() {}

STDMETHODIMP CCandidateList::QueryInterface(REFIID riid, void** ppvObj) {
  if (ppvObj == nullptr) {
    return E_INVALIDARG;
  }

  *ppvObj = nullptr;

  if (IsEqualIID(riid, IID_ITfUIElement) ||
      IsEqualIID(riid, IID_ITfCandidateListUIElement) ||
      IsEqualIID(riid, IID_ITfCandidateListUIElementBehavior)) {
    *ppvObj = (ITfCandidateListUIElementBehavior*)this;
  } else if (IsEqualIID(riid, IID_IUnknown) ||
             IsEqualIID(riid,
                        __uuidof(ITfIntegratableCandidateListUIElement))) {
    *ppvObj = (ITfIntegratableCandidateListUIElement*)this;
  }

  if (*ppvObj) {
    AddRef();
    return S_OK;
  }

  return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) CCandidateList::AddRef(void) {
  return ++_cRef;
}

STDMETHODIMP_(ULONG) CCandidateList::Release(void) {
  LONG cr = --_cRef;

  assert(_cRef >= 0);

  if (_cRef == 0) {
    delete this;
  }

  return cr;
}

STDMETHODIMP CCandidateList::GetDescription(BSTR* pbstr) {
  static auto str = SysAllocString(L"Candidate List");
  if (pbstr) {
    *pbstr = str;
  }
  return S_OK;
}

STDMETHODIMP CCandidateList::GetGUID(GUID* pguid) {
  /// 36c3c795-7159-45aa-ab12-30229a51dbd3
  *pguid = {0x36c3c795,
            0x7159,
            0x45aa,
            {0xab, 0x12, 0x30, 0x22, 0x9a, 0x51, 0xdb, 0xd3}};
  return S_OK;
}

STDMETHODIMP CCandidateList::Show(BOOL showCandidateWindow) {
  if (showCandidateWindow)
    _ui->Show();
  else
    _ui->Hide();
  return S_OK;
}

STDMETHODIMP CCandidateList::IsShown(BOOL* pIsShow) {
  *pIsShow = _ui->IsShown();
  return S_OK;
}

STDMETHODIMP CCandidateList::GetUpdatedFlags(DWORD* pdwFlags) {
  if (!pdwFlags)
    return E_INVALIDARG;

  *pdwFlags = TF_CLUIE_DOCUMENTMGR | TF_CLUIE_COUNT | TF_CLUIE_SELECTION |
              TF_CLUIE_STRING | TF_CLUIE_CURRENTPAGE;
  return S_OK;
}

STDMETHODIMP CCandidateList::GetDocumentMgr(ITfDocumentMgr** ppdim) {
  *ppdim = nullptr;
  auto pThreadMgr = _tsf->_GetThreadMgr();
  if (pThreadMgr == nullptr) {
    return E_FAIL;
  }
  if (FAILED(pThreadMgr->GetFocus(ppdim)) || (*ppdim == nullptr)) {
    return E_FAIL;
  }
  return S_OK;
}

STDMETHODIMP CCandidateList::GetCount(UINT* pCandidateCount) {
  *pCandidateCount = static_cast<UINT>(_ui->ctx().cinfo.candies.size());
  return S_OK;
}

STDMETHODIMP CCandidateList::GetSelection(UINT* pSelectedCandidateIndex) {
  *pSelectedCandidateIndex = _ui->ctx().cinfo.highlighted;
  return S_OK;
}

STDMETHODIMP CCandidateList::GetString(UINT uIndex, BSTR* pbstr) {
  *pbstr = nullptr;
  auto& cinfo = _ui->ctx().cinfo;
  if (uIndex >= cinfo.candies.size())
    return E_INVALIDARG;

  auto& str = cinfo.candies[uIndex].str;
  *pbstr = SysAllocStringLen(str.c_str(), static_cast<UINT>(str.size()) + 1);

  return S_OK;
}

STDMETHODIMP CCandidateList::GetPageIndex(UINT* pIndex,
                                          UINT uSize,
                                          UINT* puPageCnt) {
  if (!puPageCnt)
    return E_INVALIDARG;
  *puPageCnt = 1;
  if (pIndex) {
    if (uSize < *puPageCnt) {
      return E_INVALIDARG;
    }
    *pIndex = 0;
  }
  return S_OK;
}

STDMETHODIMP CCandidateList::SetPageIndex(UINT* pIndex, UINT uPageCnt) {
  if (!pIndex)
    return E_INVALIDARG;
  return S_OK;
}

STDMETHODIMP CCandidateList::GetCurrentPage(UINT* puPage) {
  *puPage = 0;
  return S_OK;
}

STDMETHODIMP CCandidateList::SetSelection(UINT nIndex) {
  _ui->ctx().cinfo.highlighted = nIndex;
  return S_OK;
}

STDMETHODIMP CCandidateList::Finalize(void) {
  Destroy();
  return S_OK;
}

STDMETHODIMP CCandidateList::Abort(void) {
  _tsf->_AbortComposition(true);
  Destroy();
  return S_OK;
}

STDMETHODIMP CCandidateList::SetIntegrationStyle(GUID guidIntegrationStyle) {
  return S_OK;
}

STDMETHODIMP CCandidateList::GetSelectionStyle(
    TfIntegratableCandidateListSelectionStyle* ptfSelectionStyle) {
  *ptfSelectionStyle = _selectionStyle;
  return S_OK;
}

STDMETHODIMP CCandidateList::OnKeyDown(WPARAM wParam,
                                       LPARAM lParam,
                                       BOOL* pIsEaten) {
  *pIsEaten = TRUE;
  return S_OK;
}

STDMETHODIMP CCandidateList::ShowCandidateNumbers(BOOL* pIsShow) {
  *pIsShow = TRUE;
  return S_OK;
}

STDMETHODIMP CCandidateList::FinalizeExactCompositionString() {
  _tsf->_AbortComposition(false);
  return E_NOTIMPL;
}

void CCandidateList::UpdateUI(const Context& ctx, const Status& status) {
  if (_ui->style().inline_preedit) {
    _ui->style().client_caps |= weasel::INLINE_PREEDIT_CAPABLE;
  } else {
    _ui->style().client_caps &= ~weasel::INLINE_PREEDIT_CAPABLE;
  }

  // Compare before storing. The first status seen in this context is a
  // baseline, not a change, so it must not raise a tip: users would get a
  // spurious icon every time they switch into the IME.
  const bool mode_changed =
      _has_last_status && (_last_status.ascii_mode != status.ascii_mode ||
                           _last_status.full_shape != status.full_shape);
  _last_status = status;
  _has_last_status = true;

  /// In UWP, candidate window will only be shown
  /// if it is owned by active view window
  //_UpdateOwner();
  _ui->Update(ctx, status);
  if (_uiStarted)
    _UpdateUIElement();

  if (status.composing) {
    // Composition takes the window back; a lingering tip must not sit in the
    // area where the preedit is drawn.
    _status_tip = false;
    // A tip still waiting for a position is no longer wanted either.
    _tip_pending = false;
    Show(_pbShow);
    return;
  }
  if (mode_changed) {
    _ShowStatusTip();
    return;
  }
  if (_status_tip) {
    const UIStyle& style = _ui->style();
    if (style.status_persistent)
      return;
    // The panel hides itself when its auto-hide timer fires; hiding earlier
    // here would cut the countdown short, which is what made a timed tip flash
    // instead of staying for show_notifications_time.
    if (_ui->IsCountingDown())
      return;
    _status_tip = false;
    Show(FALSE);
    return;
  }
  Show(FALSE);
}

void CCandidateList::UpdateStyle(const UIStyle& sty) {
  // Keep the private copy in sync: _EnsureUIWindow() and StartUI() push _style
  // into a freshly created window, so a stale copy would resurrect default
  // metrics (font, colors, status_alpha) after the window is rebuilt.
  _style = sty;
  _ui->style() = sty;
}

void CCandidateList::UpdateInputPosition(RECT const& rc) {
  // Remember it even when there is no window yet: a status tip raised before
  // the first composition has nothing else to position itself by.
  _last_input_pos = rc;
  _has_input_pos =
      !(rc.left == 0 && rc.top == 0 && rc.right == 0 && rc.bottom == 0);
  _ui->UpdateInputPosition(rc);
  // A tip that was waiting for exactly this: show it now that it can follow the
  // insertion point. Do it after the position is stored, so the window is
  // created already positioned instead of jumping from the screen corner.
  if (_tip_pending && _has_input_pos) {
    _tip_pending = false;
    _ShowStatusTip();
  }
}

void CCandidateList::Destroy() {
  // EndUI();
  Show(FALSE);
  _DisposeUIWindow();
}

void CCandidateList::DestroyAll() {
  // EndUI();
  Show(FALSE);
  _DisposeUIWindowAll();
}
UIStyle& CCandidateList::style() {
  // return _ui->style();
  return _style;
}

HWND CCandidateList::_GetActiveWnd() {
  com_ptr<ITfDocumentMgr> pDocumentMgr;
  com_ptr<ITfContext> pContext;
  com_ptr<ITfContextView> pContextView;
  com_ptr<ITfThreadMgr> pThreadMgr = _tsf->_GetThreadMgr();

  HWND w = NULL;

  // Reset current context
  _pContextDocument = nullptr;

  if (pThreadMgr != nullptr && SUCCEEDED(pThreadMgr->GetFocus(&pDocumentMgr)) &&
      SUCCEEDED(pDocumentMgr->GetTop(&pContext)) &&
      SUCCEEDED(pContext->GetActiveView(&pContextView))) {
    // Set current context
    _pContextDocument = pContext;
    pContextView->GetWnd(&w);
  }

  if (w == NULL)
    w = ::GetFocus();
  return w;
}

HRESULT CCandidateList::_UpdateUIElement() {
  HRESULT hr = S_OK;

  com_ptr<ITfUIElementMgr> pUIElementMgr;
  com_ptr<ITfThreadMgr> pThreadMgr = _tsf->_GetThreadMgr();
  if (nullptr == pThreadMgr) {
    return S_OK;
  }
  hr = pThreadMgr->QueryInterface(IID_ITfUIElementMgr, (void**)&pUIElementMgr);

  if (hr == S_OK) {
    pUIElementMgr->UpdateUIElement(uiid);
  }

  return S_OK;
}

void CCandidateList::StartUI() {
  if (_uiStarted)
    return;

  com_ptr<ITfThreadMgr> pThreadMgr = _tsf->_GetThreadMgr();
  if (!pThreadMgr) {
    return;
  }

  com_ptr<ITfUIElementMgr> pUIElementMgr;
  auto hr = pThreadMgr->QueryInterface(&pUIElementMgr);
  if (FAILED(hr))
    return;

  if (pUIElementMgr == NULL) {
    return;
  }

  if (!_ui->uiCallback())
    _ui->SetUICallBack([this](size_t* const sel, size_t* const hov,
                              bool* const next, bool* const scroll_next) {
      _tsf->HandleUICallback(sel, hov, next, scroll_next);
    });
  if (FAILED(pUIElementMgr->BeginUIElement(this, &_pbShow, &uiid)))
    return;
  _uiStarted = true;
  // pUIElementMgr->UpdateUIElement(uiid);
  if (_pbShow) {
    _ui->style() = _style;
    _MakeUIWindow();
    if (!_ui_warmed_up && _ui->hwnd() != nullptr) {
      // Warm up render resources before first visible paint in TSF path.
      _ui->Refresh();
      _ui->Hide();
      _ui_warmed_up = true;
    }
  }
}

void CCandidateList::EndUI() {
  if (!_uiStarted)
    return;

  com_ptr<ITfThreadMgr> pThreadMgr = _tsf->_GetThreadMgr();
  if (pThreadMgr) {
    com_ptr<ITfUIElementMgr> emgr;
    auto hr = pThreadMgr->QueryInterface(&emgr);
    if (FAILED(hr))
      return;
    if (emgr != NULL)
      emgr->EndUIElement(uiid);
  }
  _uiStarted = false;
  _DisposeUIWindow();
}

com_ptr<ITfContext> CCandidateList::GetContextDocument() {
  return _pContextDocument;
}

void CCandidateList::_DisposeUIWindow() {
  if (_ui == nullptr) {
    return;
  }

  _ui->Destroy();
  // The window is gone; a later repaint must not believe a tip is still up.
  _status_tip = false;
}

void CCandidateList::_DisposeUIWindowAll() {
  if (_ui == nullptr) {
    return;
  }

  // call _ui->Destroy(true) to clean resources
  _ui->Destroy(true);
  _ui_warmed_up = false;
  _status_tip = false;
}

void CCandidateList::_MakeUIWindow() {
  // Idempotent on purpose: StartUI() runs on every BeginUIElement, and
  // re-Creating an existing window would discard the insertion point already
  // reported by the host and rebuild the render resources behind it.
  if (_ui->IsWindow())
    return;
  HWND p = _GetActiveWnd();
  _ui->Create(p);
}

void CCandidateList::_EnsureUIWindow() {
  if (_ui->IsWindow())
    return;
  _ui->style() = _style;
  _MakeUIWindow();
  if (_ui->hwnd() != nullptr && !_ui_warmed_up) {
    // Warm up render resources before the first visible paint, exactly as
    // StartUI() does for the candidate path; without it the very first tip
    // pops in with an unthemed background.
    _ui->Refresh();
    _ui->Hide();
    _ui_warmed_up = true;
  }
}

bool CCandidateList::_TryWin32CaretPosition() {
  /* Why not just use the TSF route: CGetTextExtentEditSession measures the
     selection range inside an edit session, and in a context where nothing has
     been composed it has nothing to measure, so it reports no rectangle at all
     and the tip then waits forever (measured: after switching to "wait for the
     rectangle", the tip stopped appearing in a fresh tab).
     GetGUIThreadInfo answers synchronously and, for an ordinary edit control,
     holds the real caret: measured in a blank Notepad tab, rcCaret was
     (16,16,17,36) and moved to (38,16,39,36) after two characters were typed.
   */
  HWND hwnd = _GetActiveWnd();
  if (hwnd == nullptr)
    return false;

  const DWORD tid = GetWindowThreadProcessId(hwnd, nullptr);
  GUITHREADINFO gti = {sizeof(GUITHREADINFO)};
  if (!GetGUIThreadInfo(tid, &gti) || gti.hwndCaret == nullptr)
    return false;

  const int w = gti.rcCaret.right - gti.rcCaret.left;
  const int h = gti.rcCaret.bottom - gti.rcCaret.top;
  if (w <= 0 || h <= 0)
    return false;

  /* rcCaret is in the client coordinates of hwndCaret, which is the control
     that owns the caret -- not necessarily the window _GetActiveWnd() returned
     (a Notepad tab is the frame, the caret belongs to its edit child). */
  POINT pt = {gti.rcCaret.left, gti.rcCaret.bottom};
  if (!ClientToScreen(gti.hwndCaret, &pt))
    return false;

  /* Only trust a caret that sits inside the window being typed into. A stale
     queue or a host that hides its caret can leave rcCaret pointing anywhere,
     and a tip at a wrong place is what this whole path is meant to avoid. */
  RECT win;
  if (!GetWindowRect(hwnd, &win) || pt.x < win.left || pt.x > win.right ||
      pt.y < win.top || pt.y > win.bottom)
    return false;

  RECT rc = {pt.x, pt.y - h, pt.x + w, pt.y};
  UpdateInputPosition(rc);
  return _has_input_pos;
}

void CCandidateList::_ShowStatusTip() {
  const UIStyle& style = _ui->style();
  if (style.status_alpha == 0) {
    // Fully transparent is the user's way of turning the tip off; do not even
    // create a window for it.
    _status_tip = false;
    _tip_pending = false;
    Show(FALSE);
    return;
  }
  if (!_has_input_pos && !_TryWin32CaretPosition()) {
    /* Nothing reported a caret yet, which is the normal state of a freshly
       focused window: OnEndEdit only publishes it when the selection changes.
       Creating the window now would place it at (0,0) -- the corner of the
       screen, which is where this was observed -- so ask the TSF way and let
       UpdateInputPosition() show the tip once the rectangle arrives. */
    if (_pContextDocument == nullptr)
      _GetActiveWnd();  // also captures the context we need below
    if (_pContextDocument != nullptr &&
        _tsf->_UpdateCompositionWindow(_pContextDocument)) {
      _tip_pending = true;
      return;
    }
    /* No context to measure it in either. Falling through shows the tip at its
       default place, which is what this code did before; silently dropping it
       would hide a real feature. */
  }
  _tip_pending = false;
  _EnsureUIWindow();
  if (!_ui->IsWindow())
    return;
  if (_has_input_pos)
    _ui->UpdateInputPosition(_last_input_pos);
  // A zero timeout already means "do not auto hide" in the semantics of
  // show_notifications_time, which is what a persistent tip wants as well.
  const int ms = style.status_notify_time;
  if (style.status_persistent || ms <= 0)
    Show(TRUE);
  else
    _ui->ShowWithTimeout(static_cast<size_t>(ms));
  _status_tip = true;
}

void WeaselTSF::_UpdateUI(const Context& ctx, const Status& status) {
  _cand->UpdateUI(ctx, status);
}

void WeaselTSF::_StartUI() {
  _cand->StartUI();
}

void WeaselTSF::_EndUI() {
  _cand->EndUI();
}

void WeaselTSF::_ShowUI() {
  _cand->Show(TRUE);
}

void WeaselTSF::_HideUI() {
  _cand->Show(FALSE);
}

com_ptr<ITfContext> WeaselTSF::_GetUIContextDocument() {
  return _cand->GetContextDocument();
}

void WeaselTSF::_DeleteCandidateList() {
  _cand->Destroy();
}

void WeaselTSF::_SelectCandidateOnCurrentPage(size_t index) {
  m_client.SelectCandidateOnCurrentPage(index);
  // simulate a VK_SELECT presskey to get data back and DoEditSession
  // the simulated keycode must be the one make TranslateKeycode Non-Zero return
  // fix me: are there any better ways?
  INPUT inputs[2];
  inputs[0].type = INPUT_KEYBOARD;
  inputs[0].ki = {VK_SELECT, 0, 0, 0, 0};
  inputs[1].type = INPUT_KEYBOARD;
  inputs[1].ki = {VK_SELECT, 0, KEYEVENTF_KEYUP, 0, 0};
  ::SendInput(sizeof(inputs) / sizeof(INPUT), inputs, sizeof(INPUT));
}

void WeaselTSF::_HandleMousePageEvent(bool* const nextPage,
                                      bool* const scrollNextPage) {
  // from scrolling event
  if (scrollNextPage) {
    if (_cand->style().paging_on_scroll)
      m_client.ChangePage(!(*scrollNextPage));
    else {
      UINT current_select = 0, cand_count = 0;
      _cand->GetSelection(&current_select);
      _cand->GetCount(&cand_count);
      bool is_reposition = _cand->GetIsReposition();
      int offset = *scrollNextPage ? 1 : -1;
      offset = offset * (is_reposition ? -1 : 1);
      int index = (int)current_select + offset;
      if (index >= 0 && index < (int)cand_count)
        m_client.HighlightCandidateOnCurrentPage((size_t)index);
      else {
        KeyEvent ke{0, 0};
        ke.keycode = (index < 0) ? ibus::Up : ibus::Down;
        m_client.ProcessKeyEvent(ke);
      }
    }
  } else {  // from click event
    m_client.ChangePage(!(*nextPage));
  }
  _UpdateComposition(_pEditSessionContext);
}

void WeaselTSF::_HandleMouseHoverEvent(const size_t index) {
  UINT current_select = 0;
  _cand->GetSelection(&current_select);

  if (index != current_select) {
    m_client.HighlightCandidateOnCurrentPage(index);
    _UpdateComposition(_pEditSessionContext);
  }
}

void WeaselTSF::HandleUICallback(size_t* const sel,
                                 size_t* const hov,
                                 bool* const next,
                                 bool* const scroll_next) {
  if (sel)
    _SelectCandidateOnCurrentPage(*sel);
  else if (hov)
    _HandleMouseHoverEvent(*hov);
  else if (next || scroll_next)
    _HandleMousePageEvent(next, scroll_next);
}
