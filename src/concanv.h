/***************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  Console Canvas
 * Authors:   David Register
 *            Sean D'Epagnier
 *
 ***************************************************************************
 *   Copyright (C) 2018 by David S. Register                               *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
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
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.             *
 ***************************************************************************
 *
 */

#ifndef __concanv_H__
#define __concanv_H__

#include <functional>
#include <vector>

#include <wx/timer.h>

#include "ocpn_plugin.h"
#include "autopilot_route_pi.h"
#include "android_dialog.h"

//----------------------------------------------------------------------------
//   constants
//----------------------------------------------------------------------------


#define ID_LEGROUTE 1000
#define SECONDS_PER_DAY 86400

// Physical-DPI based UI scale factor (1.0 at ~100 dpi, never below 1.0).
// Used for hard-coded pixel sizes so they stay usable on high-dpi
// phones/tablets as well as desktop screens.
double APR_GetUIScale();

// Class declarations
class Routeman;

//----------------------------------------------------------------------------
// CDI
//----------------------------------------------------------------------------

class CDI:public wxWindow
{
public:
      CDI(wxWindow* parent, wxWindowID id, long style, const wxString& name);

      void OnPaint(wxPaintEvent& event);
      void SetColorScheme(PI_ColorScheme cs);
      void MouseEvent( wxMouseEvent& event );
      static int NaturalHeight();
      
      wxBrush m_backBrush;
      wxBrush m_roadBrush;
      wxPen   m_roadPen;

DECLARE_EVENT_TABLE()

};

//----------------------------------------------------------------------------
// AnnunText
//----------------------------------------------------------------------------
class AnnunText : public wxWindow
{
public:
      // sample: a usual value, which decides the least width. longest: the
      // longest one to expect, which is drawn smaller if there is no room.
      AnnunText(wxWindow *parent, wxWindowID id, const wxString& LegendElement, const wxString& ValueElement,
                const wxString& label, const wxString& sample, const wxString& longest);

      ~AnnunText();

      void SetALabel(const wxString &l);
      void SetAValue(const wxString &v);
      void OnPaint(wxPaintEvent& event);
      void RefreshFonts(void);
      void SetLegendElement(const wxString &element);
      void SetValueElement(const wxString &element);
      void SetColorScheme(PI_ColorScheme cs);
      void MouseEvent( wxMouseEvent& event );

      // The room it needs with the value below the label, or beside it
      wxSize TwoLineSize() const { return m_twoLines; }
      wxSize OneLineSize() const { return m_oneLine; }
      // Narrower than that, long values are drawn smaller
      int LeastWidth() const { return m_leastWidth; }
      void SetOneLine(bool one) { m_bOneLine = one; Refresh(); }
      
private:
      void CalculateMinSize(void);

      wxSize      m_twoLines, m_oneLine;
      int         m_leastWidth;
      bool        m_bOneLine;
      wxString    m_sample, m_longest;
      wxColour    m_ink;

      wxBrush     m_backBrush;

      wxString    m_label;
      wxString    m_value;
      wxFont      m_labelFont;
      wxFont      m_valueFont;

      wxString    m_LegendTextElement;
      wxString    m_ValueTextElement;

DECLARE_EVENT_TABLE()

};




//----------------------------------------------------------------------------
// ConsoleButton: drawn here, as the system's buttons stay bright at night
//----------------------------------------------------------------------------
class ConsoleButton : public wxWindow
{
public:
      ConsoleButton(wxWindow *parent, const wxString &label, std::function<void()> pressed);

      void SetInk(const wxColour &ink) { m_ink = ink; Refresh(); }
      void RefreshFonts();

private:
      void OnPaint(wxPaintEvent &event);

      wxString              m_label;
      std::function<void()> m_pressed;
      wxFont                m_font;
      wxColour              m_ink;
      bool                  m_bDown;
};

//----------------------------------------------------------------------------
// ConsoleCanvas
//----------------------------------------------------------------------------
class ConsoleCanvas : public wxWindow
{
public:
      ConsoleCanvas(wxWindow *frame, autopilot_route_pi &pi);
      ~ConsoleCanvas();
      void UpdateRouteData();
      void ShowWithFreshFonts(void);
      void UpdateFonts(void);
      void SetColorScheme(PI_ColorScheme cs);
      void LegRoute();
      void OnContextMenu( wxContextMenuEvent& event );
      void OnContextMenuSelection( wxCommandEvent& event );
      void ShowMenu();
      // Shows the other set of items, if it has any
      void TogglePage();
      void ToggleRoadway();
      // Is a route being followed? It is, also while the console is closed.
      void SetActive(bool active);
      bool IsActive() const { return m_bActive; }
#ifdef OWN_TITLE_ROW
      // The place the user dragged it to, or else the right edge of the chart
      void PlaceFirst();
#endif
      
      wxWindow          *m_pParent;
      wxBoxSizer        *m_pitemBoxSizerLeg;

      AnnunText         *pXTE;
      AnnunText         *pBRG;
      AnnunText         *pRNG;
      AnnunText         *pTTG;
      AnnunText         *pVMG;
      AnnunText         *pETA;
      AnnunText         *pTRNG;
      AnnunText         *pTTTG;
      CDI               *pCDI;

      wxFont            *pThisLegFont;
      bool               m_bNeedClear;
      wxBrush           *pbackBrush;

      autopilot_route_pi &m_pi;
      int page;
private:
      void OnPaint(wxPaintEvent& event);
      void OnSize(wxSizeEvent& event);

      struct Row { const char *key; AnnunText *window; };

      bool PageHasItems(int p);
      void ShowItems();
      bool SetRowLayout(int width);
      void RememberSize();
      void FitPane();
      void OnSettle(wxTimerEvent& event);
#ifdef OWN_TITLE_ROW
      void AddTitleRow();
      void MoveTo(const wxPoint& pos);
      void ResizeTo(const wxSize& size);

      android_dialog::TitleRow *m_titleRow;
      wxWindow          *m_grip;
      wxPoint            m_position;      // of the window, on the screen
#endif

      wxWindow          *m_fittedParent;  // parent at the last FitPane
      wxWindow          *m_fittedFrame;   // floating frame that FitPane has set up
      wxSize             m_least;         // the items need at least this
      wxSize             m_natural;       // and look best at this size
      int                m_usualWidth;    // for the values in full
      wxSize             m_fitted;        // client size FitPane gave the frame
      int                m_fittedPage;
      int                m_userWidth;     // chosen by the user, 0: not
      int                m_userHeight[2][2]; // the same, for page and roadway
      wxString           m_items[2];      // shown when that was chosen
      bool               m_fittedRoadway;
      bool               m_bOneLine;      // values beside the labels
      bool               m_bActive;
      std::vector<Row>   m_rows;
      ConsoleButton     *m_menuButton;    // NULL if the header bar has it
      wxTimer            m_settle;        // the user has stopped resizing
DECLARE_EVENT_TABLE()
};

#endif
