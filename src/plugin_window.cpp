// See plugin_window.h

#include "plugin_window.h"

#include <wx/wx.h>

void HideWindow(wxDialog* window) {
  window->Hide();
  // While its controls are deleted, Windows would give the focus from one to the
  // next, also to one that is half deleted
  wxWindow* focus = wxWindow::FindFocus();
  if (focus && wxGetTopLevelParent(focus) == window && window->GetParent())
    window->GetParent()->SetFocus();
}

void DeleteNow(wxDialog* window) {
  if (!window) return;
  wxWindow* holder = wxWindow::GetCapture();
  if (holder && wxGetTopLevelParent(holder) == window) holder->ReleaseMouse();
  HideWindow(window);
  delete window;
}
