#pragma once
#include <WeaselUI.h>
#include "ctffunc.h"

class WeaselTSF;

class CCandidateList : public ITfIntegratableCandidateListUIElement,
                       public ITfCandidateListUIElementBehavior {
 public:
  CCandidateList(com_ptr<WeaselTSF> pTextService);
  ~CCandidateList();

  // IUnknown
  STDMETHODIMP QueryInterface(REFIID riid, _Outptr_ void** ppvObj);
  STDMETHODIMP_(ULONG) AddRef(void);
  STDMETHODIMP_(ULONG) Release(void);

  // ITfUIElement
  STDMETHODIMP GetDescription(BSTR* pbstr);
  STDMETHODIMP GetGUID(GUID* pguid);
  STDMETHODIMP Show(BOOL showCandidateWindow);
  STDMETHODIMP IsShown(BOOL* pIsShow);

  // ITfCandidateListUIElement
  STDMETHODIMP GetUpdatedFlags(DWORD* pdwFlags);
  STDMETHODIMP GetDocumentMgr(ITfDocumentMgr** ppdim);
  STDMETHODIMP GetCount(UINT* pCandidateCount);
  STDMETHODIMP GetSelection(UINT* pSelectedCandidateIndex);
  STDMETHODIMP GetString(UINT uIndex, BSTR* pbstr);
  STDMETHODIMP GetPageIndex(UINT* pIndex, UINT uSize, UINT* puPageCnt);
  STDMETHODIMP SetPageIndex(UINT* pIndex, UINT uPageCnt);
  STDMETHODIMP GetCurrentPage(UINT* puPage);

  // ITfCandidateListUIElementBehavior methods
  STDMETHODIMP SetSelection(UINT nIndex);
  STDMETHODIMP Finalize(void);
  STDMETHODIMP Abort(void);

  // ITfIntegratableCandidateListUIElement methods
  STDMETHODIMP SetIntegrationStyle(GUID guidIntegrationStyle);
  STDMETHODIMP GetSelectionStyle(
      _Out_ TfIntegratableCandidateListSelectionStyle* ptfSelectionStyle);
  STDMETHODIMP OnKeyDown(_In_ WPARAM wParam,
                         _In_ LPARAM lParam,
                         _Out_ BOOL* pIsEaten);
  STDMETHODIMP ShowCandidateNumbers(_Out_ BOOL* pIsShow);
  STDMETHODIMP FinalizeExactCompositionString();

  /* Update */
  void UpdateUI(const weasel::Context& ctx,
                const weasel::Status& status,
                bool forceStatusTip = false);
  void UpdateStyle(const weasel::UIStyle& sty);
  void UpdateInputPosition(RECT const& rc);
  void Destroy();
  void DestroyAll();
  void StartUI();
  void EndUI();
  // Re-raise a persistent status tip whose window was torn down by a focus
  // switch. Called from the focus-in funnels; a no-op unless a persistent tip
  // was up when the window went away.
  void RestoreStatusTip();
  // Retire a shown persistent tip without touching ascii / Caps state (the
  // Esc exit). Returns false when no tip is on screen, so the caller leaves
  // the key to the application.
  bool DismissStatusTip();

  com_ptr<ITfContext> GetContextDocument();
  bool GetIsReposition() {
    if (_ui)
      return _ui->GetIsReposition();
    else
      return false;
  }

  weasel::UIStyle& style();

 private:
  // void _UpdateOwner();
  HWND _GetActiveWnd();
  HRESULT _UpdateUIElement();

  // for CCandidateList::EndUI(), after ending composition ||
  // WeaselTSF::_EndUI()
  void _DisposeUIWindow();
  // for CCandidateList::Destroy(), when inputing app exit
  void _DisposeUIWindowAll();
  void _MakeUIWindow();
  // Status tip: drawn next to the insertion point when ascii / full-half mode
  // changes while nothing is being composed.
  void _EnsureUIWindow();
  void _ShowStatusTip();
  // Pure query: fill *rc with the caret of the window being typed into,
  // converted to screen coordinates. Not const, because resolving the active
  // window goes through _GetActiveWnd(), which also refreshes
  // _pContextDocument as a side effect.
  bool _QueryWin32Caret(RECT* rc);

  std::unique_ptr<weasel::UI> _ui;
  DWORD _cRef;
  com_ptr<WeaselTSF> _tsf;
  DWORD uiid;
  TfIntegratableCandidateListSelectionStyle _selectionStyle =
      STYLE_ACTIVE_SELECTION;

  BOOL _pbShow;
  bool _uiStarted = false;
  weasel::UIStyle _style;
  bool _ui_warmed_up = false;
  // Last status seen by UpdateUI, so a real mode change can be told apart from
  // a repaint of the same state.
  weasel::Status _last_status;
  bool _has_last_status = false;
  // Last insertion point reported by the host application. A tip shown in a
  // context where nothing has been composed yet has no other position to use.
  RECT _last_input_pos = {};
  bool _has_input_pos = false;
  bool _status_tip = false;
  // A persistent tip stood here when the last focus-out destroyed the window;
  // the next focus-in puts it back. Cleared when composition takes the window.
  bool _tip_pending_restore = false;

  com_ptr<ITfContext> _pContextDocument;
};
