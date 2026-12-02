#include "stdafx.h"
#include "SwitcherSettingsDialog.h"
#include "Configurator.h"
#include <algorithm>
#include <set>
#include <rime_levers_api.h>
#include <WeaselUtility.h>
#include "WeaselDeployer.h"

namespace {
constexpr int kDefaultPageSize = 5;
constexpr int kMinPageSize = 1;
constexpr int kMaxPageSize = 9;
}  // namespace

SwitcherSettingsDialog::SwitcherSettingsDialog(RimeSwitcherSettings* settings)
    : settings_(settings),
      loaded_(false),
      modified_(false),
      original_page_size_(kDefaultPageSize) {
  api_ = (RimeLeversApi*)rime_get_api()->find_module("levers")->get_api();
}

SwitcherSettingsDialog::~SwitcherSettingsDialog() {}

void SwitcherSettingsDialog::Populate() {
  if (!settings_)
    return;
  RimeSchemaList available = {0};
  api_->get_available_schema_list(settings_, &available);
  RimeSchemaList selected = {0};
  api_->get_selected_schema_list(settings_, &selected);
  schema_list_.DeleteAllItems();
  size_t k = 0;
  std::set<RimeSchemaInfo*> recruited;
  for (size_t i = 0; i < selected.size; ++i) {
    const char* schema_id = selected.list[i].schema_id;
    for (size_t j = 0; j < available.size; ++j) {
      RimeSchemaListItem& item(available.list[j]);
      RimeSchemaInfo* info = (RimeSchemaInfo*)item.reserved;
      if (!strcmp(item.schema_id, schema_id) &&
          recruited.find(info) == recruited.end()) {
        recruited.insert(info);
        std::wstring itemwstr = u8tow(item.name);
        schema_list_.AddItem(k, 0, itemwstr.c_str());
        schema_list_.SetItemData(k, (DWORD_PTR)info);
        schema_list_.SetCheckState(k, TRUE);
        ++k;
        break;
      }
    }
  }
  for (size_t i = 0; i < available.size; ++i) {
    RimeSchemaListItem& item(available.list[i]);
    RimeSchemaInfo* info = (RimeSchemaInfo*)item.reserved;
    if (recruited.find(info) == recruited.end()) {
      recruited.insert(info);
      std::wstring itemwstr = u8tow(item.name);
      schema_list_.AddItem(k, 0, itemwstr.c_str());
      schema_list_.SetItemData(k, (DWORD_PTR)info);
      ++k;
    }
  }
  auto hotkeys_str = api_->get_hotkeys(settings_);
  if (hotkeys_str) {
    std::wstring txt = u8tow(hotkeys_str);
    hotkeys_.SetWindowTextW(txt.c_str());
  }
  loaded_ = true;
  modified_ = false;
}

void SwitcherSettingsDialog::ShowDetails(RimeSchemaInfo* info) {
  if (!info)
    return;
  std::string details;
  if (const char* name = api_->get_schema_name(info)) {
    details += name;
  }
  if (const char* author = api_->get_schema_author(info)) {
    (details += "\n\n") += author;
  }
  if (const char* description = api_->get_schema_description(info)) {
    (details += "\n\n") += description;
  }
  std::wstring txt = u8tow(details.c_str());
  description_.SetWindowTextW(txt.c_str());
}

void SwitcherSettingsDialog::PopulatePageSize() {
  original_page_size_ = kDefaultPageSize;
  RimeConfig config = {0};
  if (api_ && settings_ &&
      api_->settings_get_config(
          reinterpret_cast<RimeCustomSettings*>(settings_), &config)) {
    int value = 0;
    RimeApi* rime = rime_get_api();
    if (rime->config_get_int(&config, "menu/page_size", &value) && value >= 1) {
      original_page_size_ = value;
    }
  }
  // settings_get_config 返回内部配置的借用指针，不能 config_close。
  page_size_.LimitText(2);
  CString text;
  text.Format(L"%d", original_page_size_);
  page_size_.SetWindowText(text);
}

bool SwitcherSettingsDialog::ReadPageSize(int* value) const {
  if (!value)
    return false;
  CString text;
  page_size_.GetWindowText(text);
  if (text.IsEmpty())
    return false;
  int parsed = 0;
  for (int i = 0; i < text.GetLength(); ++i) {
    const wchar_t ch = text.GetAt(i);
    if (ch < L'0' || ch > L'9')
      return false;
    parsed = parsed * 10 + (ch - L'0');
  }
  *value = parsed;
  return true;
}

bool SwitcherSettingsDialog::ApplyPageSize() {
  int value = 0;
  if (!ReadPageSize(&value)) {
    MSG_BY_IDS(IDS_STR_PAGE_SIZE_INVALID, IDS_STR_NOT_REGULAR,
               MB_OK | MB_ICONEXCLAMATION);
    page_size_.SetFocus();
    page_size_.SetSel(0, -1);
    return false;
  }
  if (value == original_page_size_)
    return true;
  if (value < kMinPageSize || value > kMaxPageSize) {
    MSG_BY_IDS(IDS_STR_PAGE_SIZE_INVALID, IDS_STR_NOT_REGULAR,
               MB_OK | MB_ICONEXCLAMATION);
    page_size_.SetFocus();
    page_size_.SetSel(0, -1);
    return false;
  }
  if (!api_ || !settings_ ||
      !api_->customize_int(reinterpret_cast<RimeCustomSettings*>(settings_),
                           "menu/page_size", value)) {
    MSG_BY_IDS(IDS_STR_PAGE_SIZE_SAVE_FAILED, IDS_STR_SAD,
               MB_OK | MB_ICONERROR);
    page_size_.SetFocus();
    page_size_.SetSel(0, -1);
    return false;
  }
  original_page_size_ = value;
  return true;
}

LRESULT SwitcherSettingsDialog::OnInitDialog(UINT, WPARAM, LPARAM, BOOL&) {
  schema_list_.SubclassWindow(GetDlgItem(IDC_SCHEMA_LIST));
  schema_list_.SetExtendedListViewStyle(LVS_EX_FULLROWSELECT,
                                        LVS_EX_FULLROWSELECT);

  CString schema_name;
  schema_name.LoadStringW(IDS_STR_SCHEMA_NAME);
  schema_list_.AddColumn(schema_name, 0);
  CRect rc;
  schema_list_.GetClientRect(&rc);
  schema_list_.SetColumnWidth(0, rc.Width() - 20);

  description_.Attach(GetDlgItem(IDC_SCHEMA_DESCRIPTION));

  hotkeys_.Attach(GetDlgItem(IDC_HOTKEYS));
  hotkeys_.EnableWindow(FALSE);

  page_size_.Attach(GetDlgItem(IDC_PAGE_SIZE));
  PopulatePageSize();

  get_schemata_.Attach(GetDlgItem(IDC_GET_SCHEMATA));
  get_schemata_.EnableWindow(TRUE);

  Populate();
  InitCtrlRects();

  CenterWindow();
  BringWindowToTop();
  ::SetWindowPos(m_hWnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  return TRUE;
}

LRESULT SwitcherSettingsDialog::OnClose(UINT, WPARAM, LPARAM, BOOL&) {
  EndDialog(IDCANCEL);
  return 0;
}

LRESULT SwitcherSettingsDialog::OnGetSchemata(WORD, WORD, HWND hWndCtl, BOOL&) {
  HKEY hKey;
  std::wstring hPath;
  if (is_wow64())
    hPath = _T("Software\\WOW6432Node\\Rime\\Weasel");
  else
    hPath = _T("Software\\Rime\\Weasel");
  LSTATUS ret = RegOpenKey(HKEY_LOCAL_MACHINE, hPath.c_str(), &hKey);
  if (ret == ERROR_SUCCESS) {
    WCHAR value[MAX_PATH];
    DWORD len = sizeof(value);
    DWORD type = 0;
    DWORD data = 0;
    ret =
        RegQueryValueExW(hKey, L"WeaselRoot", NULL, &type, (LPBYTE)value, &len);
    if (ret == ERROR_SUCCESS && type == REG_SZ) {
      WCHAR parameters[MAX_PATH + 37];
      wcscpy_s<_countof(parameters)>(
          parameters,
          (std::wstring(L"/k \"") + value + L"\\rime-install.bat\"").c_str());
      SHELLEXECUTEINFOW cmd = {sizeof(SHELLEXECUTEINFO),
                               SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC,
                               hWndCtl,
                               L"open",
                               L"cmd",
                               parameters,
                               NULL,
                               SW_SHOW,
                               NULL,
                               NULL,
                               NULL,
                               NULL,
                               NULL,
                               NULL,
                               NULL};
      ShellExecuteExW(&cmd);
      WaitForSingleObject(cmd.hProcess, INFINITE);
      CloseHandle(cmd.hProcess);
      api_->load_settings(reinterpret_cast<RimeCustomSettings*>(settings_));
      Populate();
    }
  }
  RegCloseKey(hKey);
  return 0;
}

LRESULT SwitcherSettingsDialog::OnOK(WORD, WORD code, HWND, BOOL&) {
  if (modified_ && settings_ && schema_list_.GetItemCount() != 0) {
    const char** selection = new const char*[schema_list_.GetItemCount()];
    int count = 0;
    for (int i = 0; i < schema_list_.GetItemCount(); ++i) {
      if (!schema_list_.GetCheckState(i))
        continue;
      RimeSchemaInfo* info = (RimeSchemaInfo*)(schema_list_.GetItemData(i));
      if (info) {
        selection[count++] = api_->get_schema_id(info);
      }
    }
    if (count == 0) {
      // MessageBox(_T("至少要選用一項吧。"), _T("小狼毫不是這般用法"), MB_OK |
      // MB_ICONEXCLAMATION);
      MSG_BY_IDS(IDS_STR_ERR_AT_LEAST_ONE_SEL, IDS_STR_NOT_REGULAR,
                 MB_OK | MB_ICONEXCLAMATION);
      delete selection;
      return 0;
    }
    api_->select_schemas(settings_, selection, count);
    delete selection;
  }
  if (!ApplyPageSize())
    return 0;
  EndDialog(code);
  return 0;
}

LRESULT SwitcherSettingsDialog::OnSchemaListItemChanged(int, LPNMHDR p, BOOL&) {
  LPNMLISTVIEW lv = reinterpret_cast<LPNMLISTVIEW>(p);
  if (!loaded_ || !lv || lv->iItem < 0 ||
      lv->iItem >= schema_list_.GetItemCount())
    return 0;
  if ((lv->uNewState & LVIS_STATEIMAGEMASK) !=
      (lv->uOldState & LVIS_STATEIMAGEMASK)) {
    modified_ = true;
  } else if ((lv->uNewState & LVIS_SELECTED) &&
             !(lv->uOldState & LVIS_SELECTED)) {
    ShowDetails((RimeSchemaInfo*)(schema_list_.GetItemData(lv->iItem)));
  }
  return 0;
}
