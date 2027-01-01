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

#include "PreferencesDialog.h"

#include <vector>

#include "touch_number.h"

static void ApplyFontRecursive(wxWindow *win, const wxFont &font)
{
    win->SetFont(font);
    wxWindowList &children = win->GetChildren();
    for (wxWindowList::iterator it = children.begin(); it != children.end(); ++it)
        ApplyFontRecursive(*it, font);
}

// What the two lists of the active route items stand for, in their order. Not
// the texts of the lists: those are translated.
static const std::vector<wxString> routeItems[2] = {
    { "XTE", "BRG", "VMG", "RNG", "TTG" },
    { "Route ETA", "Route RNG", "Route TTG" } };

PreferencesDialog::PreferencesDialog(wxWindow *parent, autopilot_route_pi &pi)
    : PreferencesDialogBase(parent), m_pi(pi)
{
    // The rest of the second list, Highway and Deactivate: the console has a
    // button for the roadway, and always shows Deactivate
    while (m_cbActiveRouteItems1->GetCount() > routeItems[1].size())
        m_cbActiveRouteItems1->Delete(m_cbActiveRouteItems1->GetCount() - 1);

    m_sdbSizer1OK->SetLabel(_("Save"));
    // The X does the same as Cancel
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &) { CloseDialog(); });

#ifdef OWN_TITLE_ROW
    BuildTouchLayout();
#else
    // Information below Save and Cancel
    if (wxFlexGridSizer *buttons =
            wxDynamicCast(m_button4->GetContainingSizer(), wxFlexGridSizer)) {
        buttons->Detach(m_button4);
        buttons->RemoveGrowableCol(1);
        buttons->SetCols(1);
        buttons->AddGrowableCol(0);
        buttons->Add(m_button4, 0, wxALL | wxALIGN_RIGHT, 5);
    }

    // Use OpenCPN's (dpi / Android scaled) dialog font for every control
    wxFont *pFont = OCPNGetFont(_T("Dialog"), 0);
    if (pFont && pFont->IsOk())
        ApplyFontRecursive(this, *pFont);
    // Wide enough for the number, whatever the font and the screen
    m_sXTEP->SetMaxSize(wxDefaultSize);
    m_sXTEP->SetMinSize(wxSize(m_sXTEP->GetTextExtent("10000").x +
                               3 * m_sXTEP->GetCharHeight(), -1));

    FitToScreen();
#endif
}

// Same result as the Cancel button: discard changes and close
void PreferencesDialog::CloseDialog()
{
    Hide();
}

#ifdef OWN_TITLE_ROW
void PreferencesDialog::BuildTouchLayout()
{
    using namespace android_dialog;
    const int gap = wxMax(2, LineHeight() / 5);

    m_page = new ScrolledPage(this);
    wxPanel *in = m_page->Contents();

    // One group below the other, in two columns if the screen is wide enough
    const bool wide = UsableScreen().width >= 38 * LineHeight();
    wxBoxSizer *columns = new wxBoxSizer(wide ? wxHORIZONTAL : wxVERTICAL);
    wxBoxSizer *column[2];
    for (wxBoxSizer *&c : column) {
        c = new wxBoxSizer(wxVERTICAL);
        columns->Add(c, 0, wxEXPAND | wxALL, gap);
        if (wide && c == column[0])
            columns->AddSpacer(LineHeight());
    }
    in->SetSizer(columns);

    auto text = [in](const wxString &label) {
        return new wxStaticText(in, wxID_ANY, label);
    };
    auto group = [&](wxSizer *to, const wxString &title) {
        wxStaticText *heading = text(title);
        heading->SetFont(heading->GetFont().Bold());
        to->Add(heading, 0, wxTOP | wxBOTTOM, gap);
    };
    auto row = [&](wxSizer *to, const wxString &label, wxWindow *control,
                   const wxString &unit) {
        wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL);
        if (!label.IsEmpty())
            r->Add(text(label), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
        r->Add(control, 0, wxALIGN_CENTER_VERTICAL);
        if (!unit.IsEmpty())
            r->Add(text(unit), 0, wxALIGN_CENTER_VERTICAL | wxLEFT, gap);
        to->Add(r, 0, wxBOTTOM, gap);
        return r;
    };
    auto number = [&](wxSpinCtrl *from) {
        TouchNumber *n = new TouchNumber(in, from->GetValue(), from->GetMin(), from->GetMax());
        m_toTouch.push_back([n, from]() { n->SetValue(from->GetValue()); });
        m_fromTouch.push_back([n, from]() { from->SetValue(n->GetValue()); });
        return n;
    };
    // With its text: a check box does not return that on Android
    auto check = [&](wxSizer *to, wxCheckBox *from, wxString label) {
        wxCheckBox *box = new wxCheckBox(in, wxID_ANY, label);
        box->SetName(label);    // see SetUpDialog()
        m_toTouch.push_back([box, from]() { box->SetValue(from->GetValue()); });
        m_fromTouch.push_back([box, from]() { from->SetValue(box->GetValue()); });
        to->Add(box, 0, wxBOTTOM, gap);
    };
    auto checks = [&](wxSizer *to, wxCheckListBox *from) {
        for (unsigned int i = 0; i < from->GetCount(); i++) {
            wxCheckBox *box = new wxCheckBox(in, wxID_ANY, from->GetString(i));
            box->SetName(from->GetString(i));
            m_toTouch.push_back([box, from, i]() { box->SetValue(from->IsChecked(i)); });
            m_fromTouch.push_back([box, from, i]() { from->Check(i, box->GetValue()); });
            to->Add(box, 0, wxBOTTOM | wxRIGHT, gap);
        }
    };
    auto choice = [&](wxChoice *from) {
        wxChoice *c = new wxChoice(in, wxID_ANY);
        for (unsigned int i = 0; i < from->GetCount(); i++)
            c->Append(from->GetString(i));
        m_toTouch.push_back([c, from]() { c->SetSelection(from->GetSelection()); });
        m_fromTouch.push_back([c, from]() { from->SetSelection(c->GetSelection()); });
        return c;
    };
    auto pages = [&](wxChoicebook *from) {
        wxChoice *c = new wxChoice(in, wxID_ANY);
        for (size_t i = 0; i < from->GetPageCount(); i++)
            c->Append(from->GetPageText(i));
        m_toTouch.push_back([c, from]() { c->SetSelection(from->GetSelection()); });
        m_fromTouch.push_back([c, from]() { from->SetSelection(c->GetSelection()); });
        c->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { ShowRowsOfMode(); });
        return c;
    };

    wxSizer *to = column[0];
    group(to, _("Mode"));
    m_modeRows = to;
    m_touchMode = pages(m_cbMode);
    row(to, "", m_touchMode, "");
    TouchNumber *xte = new TouchNumber(in, 0, (int)m_sXTEP->GetMin(), (int)m_sXTEP->GetMax());
    m_toTouch.push_back([this, xte]() { xte->SetValue(wxRound(m_sXTEP->GetValue())); });
    m_fromTouch.push_back([this, xte]() { m_sXTEP->SetValue(xte->GetValue()); });
    m_rowXTE = row(to, _("XTE Multiplier"), xte, _("%"));
    m_touchBearing = pages(m_cbRoutePositionBearingMode);
    m_rowBearing = row(to, "", m_touchBearing, "");
    m_rowDistance = row(to, "", number(m_sRoutePositionBearingDistance), _("Meters"));
    m_rowAngle = row(to, _("Max Error Angle"), number(m_sRoutePositionBearingMaxAngle), "");
    m_rowTime = row(to, "", number(m_sRoutePositionBearingTime), _("Seconds"));

    group(to, _("NMEA Sentences"));
    row(to, "", choice(m_cRate), _("hz"));
    check(to, m_cbMagnetic, _("Magnetic"));
    wxFlexGridSizer *sentences = new wxFlexGridSizer(2, 0, 2 * gap);
    checks(sentences, m_cbNMEASentences);
    to->Add(sentences);

    // "GUID" and "Generate" of the desktop's dialog have no function
    group(to, _("Boundary"));
    wxTextCtrl *guid = new wxTextCtrl(in, wxID_ANY);
    m_toTouch.push_back([this, guid]() { guid->ChangeValue(m_tBoundary->GetValue()); });
    m_fromTouch.push_back([this, guid]() { m_tBoundary->SetValue(guid->GetValue()); });
    row(to, _("GUID"), guid, "");
    row(to, _("Width"), number(m_sBoundaryWidth), _("M"));

    to = column[1];
    group(to, _("Options"));
    check(to, m_cbConfirmBearingChange, _("Confirm Bearing Change\nOn Waypoint Arrival"));
    check(to, m_cbInterceptRoute, _("Intercept Route"));
    // What is in brackets goes below the list, which has one line only
    wxChoice *computation = choice(m_cComputation);
    std::vector<wxString> details;
    wxString longest;
    for (unsigned int i = 0; i < computation->GetCount(); i++) {
        wxString detail;
        const wxString name = computation->GetString(i).BeforeFirst('(', &detail).Trim();
        if (!name.IsEmpty() && !detail.IsEmpty()) {
            computation->SetString(i, name);
            detail = "(" + detail;
        } else
            detail.Clear();
        details.push_back(detail);
        if (detail.length() > longest.length())
            longest = detail;
    }
    row(to, "", computation, "");
    wxStaticText *detail = new wxStaticText(in, wxID_ANY, longest, wxDefaultPosition,
                                            wxDefaultSize, wxST_NO_AUTORESIZE);
    to->Add(detail, 0, wxBOTTOM, gap);
    auto showDetail = [computation, detail, details]() {
        const int i = computation->GetSelection();
        detail->SetLabel(i >= 0 && i < (int)details.size() ? details[i] : wxString());
    };
    m_toTouch.push_back(showDetail);
    computation->Bind(wxEVT_CHOICE, [showDetail](wxCommandEvent &) { showDetail(); });

    group(to, _("Active Route Windows"));
    wxBoxSizer *lists = new wxBoxSizer(wxHORIZONTAL);
    wxCheckListBox *items[2] = { m_cbActiveRouteItems0, m_cbActiveRouteItems1 };
    for (wxCheckListBox *list : items) {
        wxBoxSizer *l = new wxBoxSizer(wxVERTICAL);
        checks(l, list);
        lists->Add(l, 0, wxRIGHT, 2 * gap);
    }
    to->Add(lists);

    // Save and Cancel are in the header bar. Information is at the bottom right,
    // on the line of the resize corner.
    m_button4->GetContainingSizer()->Detach(m_button4);
    wxStdDialogButtonSizer *last = new wxStdDialogButtonSizer();
    last->Add(m_button4);

    wxSizer *generated = GetSizer();
    SetSizer(NULL, false);
    wxBoxSizer *outer = new wxBoxSizer(wxVERTICAL);
    outer->Add(generated);
    outer->Hide(generated, true);
    outer->Add(m_page, 1, wxEXPAND);
    outer->Add(last, 0, wxEXPAND);
    SetSizer(outer);
    // With all rows shown, so that there is room for those of every mode
    SetUpDialog(this, { m_page },
                { { _("Save"), [this]() { wxCommandEvent e; OnOk(e); } },
                  { _("Cancel"), [this]() { CloseDialog(); } } });
}

void PreferencesDialog::ShowRowsOfMode()
{
    const int mode = m_touchMode->GetSelection();
    const bool time = m_touchBearing->GetSelection() ==
                      autopilot_route_pi::preferences::TIME;
    // The pages of the desktop's dialog, in their order
    m_modeRows->Show(m_rowXTE, mode == 0, true);
    m_modeRows->Show(m_rowBearing, mode == 2, true);
    m_modeRows->Show(m_rowDistance, mode == 2 && !time, true);
    m_modeRows->Show(m_rowAngle, mode == 2 && !time, true);
    m_modeRows->Show(m_rowTime, mode == 2 && time, true);
    m_page->FitContents();
    m_page->Contents()->Layout();
    m_page->Contents()->Refresh();
}
#else

// The generated layout is sized for a desktop screen. Re-fit it with the
// current font, then make sure it is never larger than the display
// (phones / tablets, small laptop screens, rotated displays).
void PreferencesDialog::FitToScreen()
{
    SetMaxSize(wxDefaultSize);
    SetMinSize(wxDefaultSize);
    if (GetSizer()) {
        Layout();
        Fit();
    }

    wxSize ds = wxGetDisplaySize();
    wxSize sz = GetSize();
    int maxw = ds.x * 95 / 100, maxh = ds.y * 90 / 100;
    if (sz.x > maxw || sz.y > maxh) {
        sz.x = wxMin(sz.x, maxw);
        sz.y = wxMin(sz.y, maxh);
        SetSize(sz);
        Layout();
    }
    Centre(wxBOTH);
}
#endif // OWN_TITLE_ROW

bool PreferencesDialog::Show( bool show )
{
    if(show)
        LoadPreferences();
#ifdef OWN_TITLE_ROW
    if (show && !m_grown) {
        m_grown = true;
        CallAfter([this]() { android_dialog::GrowToContents(this, m_page); });
    }
#endif
    return PreferencesDialogBase::Show(show);
}

void PreferencesDialog::LoadPreferences()
{
    {
        // load preferences
        autopilot_route_pi::preferences &p = m_pi.prefs;

        // Mode
        for(unsigned int i=0; i<m_cbMode->GetPageCount(); i++)
            if(m_cbMode->GetPageText(i) == p.mode) {
                m_cbMode->SetSelection(i);
                break;
            }

        m_sXTEP->SetValue(p.xte_multiplier*100);
        m_cbRoutePositionBearingMode->SetSelection(p.route_position_bearing_mode);
        m_sRoutePositionBearingDistance->SetValue(p.route_position_bearing_distance);
        m_sRoutePositionBearingTime->SetValue(p.route_position_bearing_time);
        m_sRoutePositionBearingMaxAngle->SetValue(p.route_position_bearing_max_angle);
        // Active Route Window
        wxCheckListBox *cbActiveRouteItems[2] = {m_cbActiveRouteItems0, m_cbActiveRouteItems1};
        for(unsigned int ind = 0; ind < 2; ind++)
            for(unsigned int i=0; i<routeItems[ind].size(); i++)
                cbActiveRouteItems[ind]->Check(i, p.ActiveRouteLabel(ind, routeItems[ind][i]));

        // Waypoint Arrival
        m_cbConfirmBearingChange->SetValue(p.confirm_bearing_change);
        m_cbInterceptRoute->SetValue(p.intercept_route);
        m_cComputation->SetSelection(p.computation == autopilot_route_pi::preferences::MERCATOR);

        // Boundary
        m_tBoundary->SetValue(p.boundary_guid);
        m_sBoundaryWidth->SetValue(p.boundary_width);

        // NMEA output
        long l;
        m_cRate->SetSelection(0);
        for(unsigned int i=0; i<m_cRate->GetCount(); i++)
            if(m_cRate->GetString(i).ToLong(&l) && l == p.rate) {
                m_cRate->SetSelection(i);
                break;
            }

        m_cbMagnetic->SetValue(p.magnetic);
        for(unsigned int i=0; i<m_cbNMEASentences->GetCount(); i++)
            if(p.nmea_sentences.find(m_cbNMEASentences->GetString(i)) != p.nmea_sentences.end())
                m_cbNMEASentences->Check(i, p.nmea_sentences[m_cbNMEASentences->GetString(i)]);
    }
#ifdef OWN_TITLE_ROW
    for (auto &show : m_toTouch)
        show();
    ShowRowsOfMode();
#else
    FitToScreen();
#endif
}


void PreferencesDialog::OnMode( wxChoicebookEvent& event )
{
}

void PreferencesDialog::OnInformation( wxCommandEvent& event )
{
    wxLaunchDefaultBrowser("https://github.com/seandepagnier/autopilot_route_pi");
}

void PreferencesDialog::OnCancel( wxCommandEvent& event )
{
    CloseDialog();
}

void PreferencesDialog::OnOk( wxCommandEvent& event )
{
#ifdef OWN_TITLE_ROW
    for (auto &take : m_fromTouch)
        take();
#endif
    autopilot_route_pi::preferences &p = m_pi.prefs;

    // Mode
    p.mode = m_cbMode->GetPageText(m_cbMode->GetSelection());
    p.xte_multiplier = m_sXTEP->GetValue() / 100.0;
    p.route_position_bearing_mode = (autopilot_route_pi::preferences::RoutePositionBearingMode)
        m_cbRoutePositionBearingMode->GetSelection();
    p.route_position_bearing_distance = m_sRoutePositionBearingDistance->GetValue();
    p.route_position_bearing_time = m_sRoutePositionBearingTime->GetValue();
    p.route_position_bearing_max_angle = m_sRoutePositionBearingMaxAngle->GetValue();
    
    // Active Route Window
    wxCheckListBox *cbActiveRouteItems[2] = {m_cbActiveRouteItems0, m_cbActiveRouteItems1};
    for(unsigned int ind = 0; ind < 2; ind++)
        for(unsigned int i=0; i<routeItems[ind].size(); i++)
            p.active_route_labels[ind][routeItems[ind][i]] = cbActiveRouteItems[ind]->IsChecked(i);

    // Waypoint Arrival
    p.confirm_bearing_change = m_cbConfirmBearingChange->GetValue();
    p.intercept_route = m_cbInterceptRoute->GetValue();
    p.computation = (autopilot_route_pi::preferences::ComputationType)m_cComputation->GetSelection();

    // Boundary
    p.boundary_guid = m_tBoundary->GetValue();
    p.boundary_width = m_sBoundaryWidth->GetValue();

    // NMEA output
    long l;
    if(m_cRate->GetStringSelection().ToLong(&l))
        p.rate = l;
    p.magnetic = m_cbMagnetic->GetValue();
    for(unsigned int i=0; i<m_cbNMEASentences->GetCount(); i++)
        p.nmea_sentences[m_cbNMEASentences->GetString(i)] = m_cbNMEASentences->IsChecked(i);

    Hide();
    m_pi.PreferencesChanged();
}
