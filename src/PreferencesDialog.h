/******************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  autopilot_route Plugin
 * Author:   Sean D'Epagnier
 *
 ***************************************************************************
 *   Copyright (C) 2018 by Sean D'Epagnier                                 *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 3 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 */

#include <functional>
#include <vector>

#include "autopilot_route_pi.h"
#include "AutopilotRouteUI.h"

#include "android_dialog.h"    // OWN_TITLE_ROW

class PreferencesDialog : public PreferencesDialogBase
{
public:
    PreferencesDialog(wxWindow *parent, autopilot_route_pi &pi );

    bool Show( bool show = true );
private:
    void OnMode( wxChoicebookEvent& event );
    void OnInformation( wxCommandEvent& event );
    void OnCancel( wxCommandEvent& event );
    void OnOk( wxCommandEvent& event );

    void LoadPreferences();
    void CloseDialog();

#ifdef OWN_TITLE_ROW
    // Android: a layout for a finger. The generated controls are hidden, but
    // still hold the values, so that loading and saving is the same.
    void BuildTouchLayout();
    void ShowRowsOfMode();
    bool m_grown = false;

    android_dialog::ScrolledPage *m_page = nullptr;
    std::vector<std::function<void()>> m_toTouch, m_fromTouch;
    wxChoice *m_touchMode = nullptr, *m_touchBearing = nullptr;
    // Rows for one mode only, and the sizer they are in
    wxSizer *m_modeRows = nullptr;
    wxSizer *m_rowXTE = nullptr, *m_rowBearing = nullptr, *m_rowDistance = nullptr;
    wxSizer *m_rowAngle = nullptr, *m_rowTime = nullptr;
#else
    void FitToScreen();
#endif

    autopilot_route_pi &m_pi;
};
