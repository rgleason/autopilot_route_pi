/******************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  Console Canvas
 * Author:   David Register
 *
 ***************************************************************************
 *   Copyright (C) 2010 by David S. Register                               *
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
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 *
 *
 *
 */


#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
  #include "wx/wx.h"
#endif //precompiled headers

#include <wx/aui/aui.h>
#include <wx/dcbuffer.h>

#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "wx/datetime.h"
#include <cmath>
#include <wx/math.h>

#include "concanv.h"
#include "georef.h"


double APR_GetUIScale()
{
    static double scale = 0;
    if (scale > 0)
        return scale;
    scale = 1.0;
    double mm = PlugInGetDisplaySizeMM();          // physical width in mm
    int px = wxGetDisplaySize().x;                 // width in pixels
    if (mm > 10 && px > 0) {
        double ppmm = px / mm;                     // ~3.94 px/mm at 100 dpi
        scale = wxMax(1.0, ppmm / 3.94);
    }
    // OpenCPN's GUI scale (user setting; on Android it already includes a
    // dpi component) - take the larger one so it is never applied twice
    double user = GetOCPNGUIToolScaleFactor_PlugIn();
    if (user > 0.5 && user < 6.0)
        scale = wxMax(scale, user);
    scale = wxMin(scale, 6.0);
    return scale;
}

enum eMenuItems {
    ID_DEACTIVATE,
    ID_PREFERENCES,
    ID_UNDOCK,
    ID_PAGE,
    ID_ROADWAY
} menuItems;

// Text on the black console: white by day, and dimmed as OpenCPN's charts are
static wxColour InkFor( PI_ColorScheme cs )
{
    switch( cs ) {
        case PI_GLOBAL_COLOR_SCHEME_DUSK:  return wxColour( 180, 180, 180 );
        case PI_GLOBAL_COLOR_SCHEME_NIGHT: return wxColour( 110, 110, 110 );
        default:                           return *wxWHITE;
    }
}

//------------------------------------------------------------------------------
//    ConsoleCanvas Implementation
//------------------------------------------------------------------------------
BEGIN_EVENT_TABLE(ConsoleCanvas, wxWindow)
    EVT_PAINT(ConsoleCanvas::OnPaint)
    EVT_SIZE(ConsoleCanvas::OnSize)
    EVT_CONTEXT_MENU(ConsoleCanvas::OnContextMenu)
    EVT_MENU(ID_DEACTIVATE, ConsoleCanvas::OnContextMenuSelection)
    EVT_MENU(ID_PREFERENCES, ConsoleCanvas::OnContextMenuSelection)
    EVT_MENU(ID_UNDOCK, ConsoleCanvas::OnContextMenuSelection)
    EVT_MENU(ID_PAGE, ConsoleCanvas::OnContextMenuSelection)
    EVT_MENU(ID_ROADWAY, ConsoleCanvas::OnContextMenuSelection)
    
END_EVENT_TABLE()

// Define a constructor for my canvas
ConsoleCanvas::ConsoleCanvas( wxWindow *frame, autopilot_route_pi &pi )
:         wxWindow( frame, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE,
                    wxS("AutopilotRouteConsole") ), m_pi(pi)
{
    page = 0;
    pbackBrush = NULL;
    m_bNeedClear = false;
    m_fittedParent = NULL;
    m_fittedFrame = NULL;
    m_fittedPage = 0;
    m_userWidth = 0;
    m_userHeight[0][0] = m_userHeight[0][1] = 0;
    m_userHeight[1][0] = m_userHeight[1][1] = 0;
    m_fittedRoadway = true;
    m_bOneLine = false;
    m_bActive = false;
    m_menuButton = NULL;

//    long style = wxBORDER_NONE;//0;//wxSIMPLE_BORDER | wxCLIP_CHILDREN;
//#ifdef __WXOSX__
//    style |= wxSTAY_ON_TOP;
//#endif

//    wxDialog::Create( frame, wxID_ANY, _T(""), wxDefaultPosition, wxDefaultSize, style );
    
    m_pParent = frame;

    m_pitemBoxSizerLeg = new wxBoxSizer( wxVERTICAL );
#ifdef OWN_TITLE_ROW
    AddTitleRow();
#endif

    // In the order they are shown in. The keys are those in the configuration.
    struct { const char *key; AnnunText *&window; wxString label; const char *sample, *longest; } rows[] = {
        { "XTE", pXTE, _("XTE") + " R", "99.99", "999.99" },
        { "BRG", pBRG, _("BRG"), "359", "359" },
        { "RNG", pRNG, _("RNG"), "99.99", "99.99/99.99" },
        { "Route RNG", pTRNG, _("Route RNG"), "999.9", "9999.9" },
        { "VMG", pVMG, _("VMG"), "99.99", "99.99" },
        { "Route ETA", pETA, _("Route ETA"), "00:00", "Dec 30 00:00" },
        { "Route TTG", pTTTG, _("Route TTG"), "00:00:00", "00d 00:00" },
        { "TTG", pTTG, _("TTG"), "00:00:00", "000:00:00" },
    };
    for( auto &row : rows ) {
        row.window = new AnnunText( this, wxID_ANY, wxS("Console Legend"), wxS("Console Value"),
                                    row.label, row.sample, row.longest );
        m_pitemBoxSizerLeg->Add( row.window, 1, wxEXPAND | wxALL, 2 );
        m_rows.push_back( { row.key, row.window } );
    }

    //    Create CDI Display Window
    pCDI = new CDI( this, -1, wxSIMPLE_BORDER, _T("CDI") );
    m_pitemBoxSizerLeg->Add( pCDI, 1, wxALL | wxEXPAND, 2 );

    // Deactivate button
    pDeactivate = new ConsoleButton( this, _("Deactivate"),
                                     [this]() { if( m_bActive ) m_pi.DeactivateRoute(); } );
    wxBoxSizer *bottom = new wxBoxSizer( wxHORIZONTAL );
    bottom->Add( pDeactivate, 1, wxEXPAND );
#ifndef OWN_TITLE_ROW   // that has a menu button
    m_menuButton = new ConsoleButton( this, wxString::FromUTF8( "\xE2\x89\xA1" ),
                                      [this]() { ShowMenu(); } );
    bottom->Add( m_menuButton, 0, wxEXPAND | wxLEFT, 3 );
#endif
    m_pitemBoxSizerLeg->Add( bottom, 0, wxALL | wxEXPAND, 2 );
#ifdef OWN_TITLE_ROW
    m_pitemBoxSizerLeg->Add( m_grip, 0, wxALIGN_RIGHT );
#endif

    SetSizer( m_pitemBoxSizerLeg );      // use the sizer for layout
    SetActive( false );
    ShowItems();
    SetSize( m_natural );
    // The frame gets the least size, see FitPane()
    SetMinSize( wxSize( 1, 1 ) );

    m_settle.SetOwner( this );
    Bind( wxEVT_TIMER, &ConsoleCanvas::OnSettle, this, m_settle.GetId() );

    wxFileConfig *pConf = GetOCPNConfigObject();
    pConf->SetPath ( _T( "/Settings/AutopilotRoute" ) );
#ifdef __WXGTK__
//    Move(0, 0);        // workaround for gtk autocentre dialog behavior
#endif
//    Move(pConf->Read ( _T ( "ConsolePosX" ), 20L ), pConf->Read ( _T ( "ConsolePosY" ), 20L ));
}

ConsoleCanvas::~ConsoleCanvas()
{
    wxFileConfig *pConf = GetOCPNConfigObject();
    pConf->SetPath ( _T( "/Settings/AutopilotRoute" ) );
    wxPoint p = GetPosition();
    pConf->Write ( _T ( "ConsolePosX" ), p.x );
    pConf->Write ( _T ( "ConsolePosY" ), p.y );
    // child windows (including pCDI) are destroyed by wxWidgets
}
    
void ConsoleCanvas::SetColorScheme( PI_ColorScheme cs )
{
    pbackBrush = wxTheBrushList->FindOrCreateBrush( *wxBLACK,
            wxBRUSHSTYLE_SOLID );
    SetBackgroundColour( *wxBLACK );

    //  Also apply color scheme to all known children

    for( Row &row : m_rows )
        row.window->SetColorScheme( cs );
    for( ConsoleButton *button : { m_menuButton, pDeactivate } )
        if( button )
            button->SetInk( InkFor( cs ) );
    pCDI->SetColorScheme( cs );
#ifdef OWN_TITLE_ROW
    m_titleRow->SetColours();
#endif
    Refresh();
}

void ConsoleCanvas::OnPaint( wxPaintEvent& event )
{
    wxPaintDC dc( this );

#if 0    
    if( g_pRouteMan->GetpActiveRoute() ) {
        if( m_bNeedClear ) {
            pThisLegText->Refresh();
            m_bNeedClear = false;
        }

        UpdateRouteData();
    }
#endif    
}

void ConsoleCanvas::OnSize( wxSizeEvent& event )
{
    event.Skip();   // the sizer does the layout

    // Dragged into or out of a dock: wxAUI has put this window into another one,
    // and a new floating frame has neither the right size nor a least size.
    if( m_fittedParent && GetParent() != m_fittedParent ) {
        m_fittedParent = GetParent();
        CallAfter( [this]() { FitPane(); } );
    }

    // Wide enough now for the values beside the labels, or no longer
    if( m_fittedParent && SetRowLayout( GetClientSize().x ) ) {
        Layout();
#ifndef OWN_TITLE_ROW   // the resize corner tells when the user has finished
        m_settle.StartOnce( 250 );
#endif
    }
}

void ConsoleCanvas::OnSettle( wxTimerEvent& event )
{
    // Not while the user is still dragging the border
    if( wxGetMouseState().LeftIsDown() )
        m_settle.StartOnce( 250 );
    else
        FitPane();
}

// Puts the values beside the labels if this width has room for all of them.
// Returns whether that has changed.
bool ConsoleCanvas::SetRowLayout( int width )
{
    // The rows of both pages, so that the width is the same for both
    int one = 0, two = 0;
    for( Row &row : m_rows )
        if( m_pi.prefs.ActiveRouteLabel( 0, row.key ) || m_pi.prefs.ActiveRouteLabel( 1, row.key ) ) {
            one = wxMax( one, row.window->OneLineSize().x );
            two = wxMax( two, row.window->TwoLineSize().x );
        }
    const int border = 4;       // of the rows in the sizer
    const bool oneLine = one > 0 && width >= one + border;
    for( Row &row : m_rows ) {
        const wxSize size = oneLine ? row.window->OneLineSize() : row.window->TwoLineSize();
        row.window->SetMinSize( wxSize( wxMax( two, 10 ), size.y ) );
        row.window->SetOneLine( oneLine );
    }
    const bool changed = oneLine != m_bOneLine;
    m_bOneLine = oneLine;
    return changed;
}

void ConsoleCanvas::ToggleRoadway()
{
    RememberSize();
    m_pi.prefs.roadway = !m_pi.prefs.roadway;
    FitPane();
}

void ConsoleCanvas::SetActive( bool active )
{
    m_bActive = active;
    // As wide as the longer text, or the window changes its width
    pDeactivate->SetText( active ? _("No route") : _("Deactivate") );
    wxSize size = pDeactivate->GetMinSize();
    pDeactivate->SetText( active ? _("Deactivate") : _("No route") );
    size.IncTo( pDeactivate->GetMinSize() );
    pDeactivate->SetMinSize( size );
    pDeactivate->Activate( active );
    if( !active )       // not the last values of a route that has ended
        for( Row &row : m_rows ) {
            row.window->SetAValue( _T("---") );
            row.window->Refresh();
        }
    pCDI->Refresh();
}

bool ConsoleCanvas::PageHasItems( int p )
{
    for( Row &row : m_rows )
        if( m_pi.prefs.ActiveRouteLabel( p, row.key ) )
            return true;
    return false;
}

void ConsoleCanvas::TogglePage()
{
    // An empty page would leave nothing to click on to come back
    if( !PageHasItems( !page ) )
        return;
    RememberSize();
    page = !page;
    FitPane();
}

// Shows the items of this page, and works out what room they need.
void ConsoleCanvas::ShowItems()
{
    if( !PageHasItems( page ) && PageHasItems( !page ) )
        page = !page;

    // The roadway takes the height that is left over, and the text rows keep
    // theirs. Without a roadway the rows share it, so that there is no gap.
    const bool road = m_pi.prefs.roadway;
    wxString items;
    for( Row &row : m_rows ) {
        const bool show = m_pi.prefs.ActiveRouteLabel( page, row.key );
        row.window->Show( show );
        m_pitemBoxSizerLeg->GetItem( row.window )->SetProportion( road ? 0 : 1 );
        if( show )
            items << row.key << ";";
    }
    if( items.IsEmpty() )
        pXTE->Show();       // nothing chosen on either page
    pCDI->Show( road );
    // A height chosen for other items does not suit these
    if( items != m_items[page] ) {
        m_items[page] = items;
        m_userHeight[page][0] = m_userHeight[page][1] = 0;
    }

    wxAuiManager *mgr = GetFrameAuiManager();
    const bool docked = mgr && mgr->GetPane( this ).IsOk() && mgr->GetPane( this ).IsDocked();
    SetRowLayout( docked ? GetClientSize().x : m_userWidth );
    m_least = m_natural = m_pitemBoxSizerLeg->CalcMin();
    if( road )
        m_natural.y += CDI::NaturalHeight() - pCDI->GetMinSize().y;
}

// Has the user resized the window since FitPane()? Then keep that size.
void ConsoleCanvas::RememberSize()
{
    wxAuiManager *mgr = GetFrameAuiManager();
    if( !mgr )
        return;
    const wxAuiPaneInfo &pane = mgr->GetPane( this );
    if( !pane.IsOk() || !pane.frame || pane.frame != m_fittedFrame )
        return;
    const wxSize now = pane.frame->GetClientSize();
    if( now.x != m_fitted.x )
        m_userWidth = now.x;
    if( now.y != m_fitted.y )
        m_userHeight[m_fittedPage][m_fittedRoadway] = now.y;
    m_fitted = now;
}

// Shows the items of this page, and makes the window as large as they need or
// as the user wants it. The least size of the frame keeps all of them visible.
void ConsoleCanvas::FitPane()
{
    RememberSize();
    ShowItems();

    wxAuiManager *mgr = GetFrameAuiManager();
    if( !mgr || !mgr->GetPane( this ).IsOk() )
        return;

    const int height = m_userHeight[page][m_pi.prefs.roadway];
    wxSize size( m_userWidth ? m_userWidth : m_natural.x, height ? height : m_natural.y );
    size.IncTo( m_least );
#ifdef OWN_TITLE_ROW
    size.DecTo( android_dialog::UsableScreen().GetSize() );
#endif

    // Small least sizes here: wxAUI copies them once, and they would then stay
    // the same for the other page. The frame has the right one.
    {
        wxAuiPaneInfo &pane = mgr->GetPane( this );
        pane.MinSize( wxSize( 1, 1 ) ).BestSize( m_natural );
        if( pane.frame ) {
            pane.FloatingPosition( pane.frame->GetPosition() );
            pane.FloatingSize( size + pane.frame->GetSize() - pane.frame->GetClientSize() );
        } else
            pane.FloatingSize( size );
        mgr->Update();
    }

    wxAuiPaneInfo &pane = mgr->GetPane( this );
    m_fittedParent = GetParent();
    m_fittedFrame = NULL;       // docked
    if( pane.IsOk() && pane.frame ) {
        wxWindow *frame = pane.frame;
        m_fittedFrame = frame;
        const wxSize border = frame->GetSize() - frame->GetClientSize();
#ifdef OWN_TITLE_ROW
        // The resize corner sees to the least size
        android_dialog::IgnorePan( frame );
        frame->SetMinSize( wxSize( 1, 1 ) );
#else
        frame->SetMinSize( m_least + border );
#endif
        if( frame->GetClientSize() != size )
            frame->SetSize( size + border );
        pane.FloatingSize( frame->GetSize() );
        m_fitted = frame->GetClientSize();
        m_fittedPage = page;
        m_fittedRoadway = m_pi.prefs.roadway;
#ifdef OWN_TITLE_ROW
        MoveTo( pane.floating_pos );    // back on the screen, if it has grown
#endif
    }
    Layout();
    Refresh();
}

#ifdef OWN_TITLE_ROW
// Android draws no title bar and no border, so there is nothing to drag. These
// do the same: a header bar with an X, and a corner for resizing.
void ConsoleCanvas::AddTitleRow()
{
    using namespace android_dialog;
    Frame frame;
    frame.rect = [this]() {
        wxAuiManager *mgr = GetFrameAuiManager();
        if( mgr && mgr->GetPane( this ).IsOk() && mgr->GetPane( this ).frame )
            return mgr->GetPane( this ).frame->GetRect();
        return wxRect( ClientToScreen( wxPoint( 0, 0 ) ), GetSize() );
    };
    frame.move = [this]( const wxPoint &pos ) { MoveTo( pos ); };
    frame.resize = [this]( const wxSize &size ) { ResizeTo( size ); };
    frame.close = [this]() { m_pi.HideConsoleCanvas(); };
    frame.menu = [this]() { ShowMenu(); };
    frame.changed = [this]() {
        FitPane();
        wxAuiManager *mgr = GetFrameAuiManager();
        wxFileConfig *pConf = GetOCPNConfigObject();
        if( !pConf || !mgr || !mgr->GetPane( this ).IsOk() )
            return;
        const wxPoint pos = mgr->GetPane( this ).floating_pos;
        pConf->SetPath( _T( "/Settings/AutopilotRoute" ) );
        pConf->Write( "TouchPosX", pos.x );
        pConf->Write( "TouchPosY", pos.y );
    };

    IgnorePan( this );
    StylePane( this, *wxBLACK, *wxWHITE, LineHeight() );
    m_titleRow = new TitleRow( this, _("AP Route"), frame );
    m_titleRow->SetMinSize( m_titleRow->GetSizer()->GetMinSize() );
    m_pitemBoxSizerLeg->Add( m_titleRow, 0, wxEXPAND );
    m_grip = NewResizeGrip( this, frame, wxColour( 128, 128, 128 ) );
}

void ConsoleCanvas::MoveTo( const wxPoint &to )
{
    wxAuiManager *mgr = GetFrameAuiManager();
    if( !mgr || !mgr->GetPane( this ).IsOk() )
        return;
    wxAuiPaneInfo &pane = mgr->GetPane( this );
    // The header bar stays on the screen
    const wxRect screen = android_dialog::UsableScreen();
    const wxSize size = pane.frame ? pane.frame->GetSize() : GetSize();
    wxPoint pos( wxMax( screen.x, wxMin( to.x, screen.GetRight() + 1 - size.x ) ),
                 wxMax( screen.y, wxMin( to.y, screen.GetBottom() + 1 -
                                                   m_titleRow->GetMinSize().y ) ) );
    pane.FloatingPosition( pos ).Float().Dockable( false );
    if( !pane.frame )
        mgr->Update();
    else if( pane.frame->GetPosition() != pos )
        pane.frame->Move( pos );
}

void ConsoleCanvas::ResizeTo( const wxSize &to )
{
    wxAuiManager *mgr = GetFrameAuiManager();
    if( !mgr || !mgr->GetPane( this ).IsOk() || !mgr->GetPane( this ).frame )
        return;
    wxAuiPaneInfo &pane = mgr->GetPane( this );
    wxSize size = to;
    size.IncTo( m_least + pane.frame->GetSize() - pane.frame->GetClientSize() );
    if( size == pane.frame->GetSize() )
        return;
    pane.FloatingSize( size );
    pane.frame->SetSize( size );
    Layout();
    Refresh();
}

void ConsoleCanvas::PlaceFirst()
{
    // The toolbar is at the left and the top
    const wxRect screen = android_dialog::UsableScreen();
    wxRect chart = screen;
    if( wxWindow *canvas = GetOCPNCanvasWindow() )
        chart = wxRect( canvas->GetScreenPosition(), canvas->GetSize() );
    const wxSize size = m_fittedFrame ? m_fittedFrame->GetSize() : GetSize();
    wxPoint pos( chart.GetRight() + 1 - size.x - GetCharHeight() / 2,
                 chart.y + wxMax( 0, ( chart.height - size.y ) / 2 ) );

    wxFileConfig *pConf = GetOCPNConfigObject();
    if( pConf ) {
        pConf->SetPath( _T( "/Settings/AutopilotRoute" ) );
        pos.x = pConf->Read( "TouchPosX", (long) pos.x );
        pos.y = pConf->Read( "TouchPosY", (long) pos.y );
    }
    // The screen may have been turned since then
    pos.y = wxMin( pos.y, screen.GetBottom() + 1 - size.y );
    MoveTo( pos );
}
#endif

void ConsoleCanvas::OnContextMenu( wxContextMenuEvent& event ) {
    ShowMenu();
}

void ConsoleCanvas::ShowMenu() {
    wxMenu menu;
    wxMenu* contextMenu = &menu;
    wxMenuItem* btnDeactivate = new wxMenuItem(contextMenu, ID_DEACTIVATE, _("Deactivate"), _T("") );
    wxMenuItem* btnPage = new wxMenuItem(contextMenu, ID_PAGE, page ? _("Show Leg") : _("Show Route"), _T("") );
    wxMenuItem* btnRoadway = new wxMenuItem(contextMenu, ID_ROADWAY, m_pi.prefs.roadway ? _("Roadway Off") : _("Roadway On"), _T("") );
    wxMenuItem* btnPreferences = new wxMenuItem(contextMenu, ID_PREFERENCES, _("Preferences"), _T("") );
#ifdef __OCPN__ANDROID__
    // Menus have the small system font there
    const wxFont *font = GetOCPNScaledFont_PlugIn( wxS("Menu"), 0 );
    if( font && font->IsOk() ) {
        btnDeactivate->SetFont( *font );
        btnPage->SetFont( *font );
        btnRoadway->SetFont( *font );
        btnPreferences->SetFont( *font );
    }
#endif
    contextMenu->Append( btnDeactivate );
    btnDeactivate->Enable( m_bActive );
    if( PageHasItems( !page ) )
        contextMenu->Append( btnPage );
    contextMenu->Append( btnRoadway );
    contextMenu->Append( btnPreferences );
#ifndef OWN_TITLE_ROW   // always floating there
    contextMenu->Append( new wxMenuItem(contextMenu, ID_UNDOCK, _("Undock"), _T("") ) );
#endif

    PopupMenu( contextMenu );
    if( !PageHasItems( !page ) )
        delete btnPage;     // not in the menu
}

void ConsoleCanvas::OnContextMenuSelection( wxCommandEvent& event ) {
    switch( event.GetId() ) {
        case ID_DEACTIVATE:
            m_pi.DeactivateRoute();
            break;
        case ID_PREFERENCES:
            m_pi.ShowPreferences();
            break;
        case ID_PAGE:
            TogglePage();
            break;
        case ID_ROADWAY:
            ToggleRoadway();
            break;
        case ID_UNDOCK: {
            wxAuiManager *mgr = GetFrameAuiManager();
            if (mgr && mgr->GetPane(this).IsOk()) {
                mgr->GetPane(this).Float();
                FitPane();
            }
            break;
        }
    }
}

void ConsoleCanvas::UpdateRouteData()
{
    wxString str_buf;
    double sog, cog, brg, xte, rng, nrng;
    if(!m_pi.GetConsoleInfo(sog, cog, brg, xte, &rng, &nrng))
        return;
    
    wxString cogstr;
//            if( g_bShowTrue )
    cogstr << wxString::Format( "%6.0f", brg );
//            if( g_bShowMag )
//                cogstr << wxString::Format( wxString("%6.0f(M)", wxConvUTF8 ), gFrame->GetMag( dcog ) );
    pBRG->SetAValue( cogstr );

    // VMG
    // VMG is always to next waypoint, not to end of route
    // VMG is SOG x cosine (difference between COG and BRG to Waypoint)
    double VMG = 0.;
    if( !isnan(cog) && !isnan(sog) )
    {
        VMG = sog * cos( ( brg - cog ) * M_PI / 180. ) ;
        str_buf.Printf( _T("%6.2f"), toUsrSpeed_Plugin( VMG ) );
    }
    else
        str_buf = _T("---");

    pVMG->SetAValue( str_buf );
        
    wxString srng;
    double deltarng = fabs( rng - nrng );
    // show if there is more than 10% difference in ranges, etc...        
    if( ( deltarng > .01 ) && ( ( deltarng / rng ) > .10 ) && ( rng < 10.0 ) ) {
        if( nrng < 10.0 )
            srng.Printf( _T("%5.2f/%5.2f"), toUsrDistance_Plugin( rng ), toUsrDistance_Plugin( nrng ) );
        else
            srng.Printf( _T("%5.1f/%5.1f"), toUsrDistance_Plugin( rng ), toUsrDistance_Plugin( nrng ) );
    } else {
        if( rng < 10.0 )
            srng.Printf( _T("%6.2f"), toUsrDistance_Plugin( rng ) );
        else
            srng.Printf( _T("%6.1f"), toUsrDistance_Plugin( rng ) );
    }
            
    //RNG to the next WPT
    pRNG->SetAValue( srng );
    // XTE
    str_buf.Printf( _T("%6.2f"), toUsrDistance_Plugin( fabs(xte) ));
    pXTE->SetAValue( str_buf );
    if( xte < 0 )
        pXTE->SetALabel( _("XTE") + " L" );
    else
        pXTE->SetALabel( _("XTE") + " R" );
    
    // TTG
    // In all cases, ttg/eta are declared invalid if VMG <= 0.
    // If showing only "this leg", use VMG for calculation of ttg
    wxString ttg_s;
    if( ( VMG > 0. ) && !isnan(cog) && !isnan(sog) ) {
        float ttg_sec = ( rng / VMG ) * 3600.;
        wxTimeSpan ttg_span( 0, 0, long( ttg_sec ), 0 );
        ttg_s = ttg_span.Format();
    } else
        ttg_s = _T("---");
    
    pTTG->SetAValue( ttg_s );

    //    Remainder of route
    float trng = rng;

    ap_route &rt = m_pi.m_route;
    int n_addflag = 0;
    double lat0, lon0;
    for(ap_route_iterator it = rt.begin(); it != rt.end(); it++) {
        waypoint &wp = *it;
        if( n_addflag ) {
            double dist;
            APR_ll_gc_ll_reverse(lat0, lon0, wp.lat, wp.lon, 0, &dist);
            trng += dist;
        }
        lat0 = wp.lat, lon0 = wp.lon;

        if( wp.GUID == m_pi.m_next_route_wp_GUID)
            n_addflag=1;
    }

    //                total rng
    wxString strng;
    if( trng < 10.0 )
        strng.Printf( _T("%6.2f"), toUsrDistance_Plugin( trng ) );
    else
        strng.Printf( _T("%6.1f"), toUsrDistance_Plugin( trng ) );

    pTRNG->SetAValue( strng );

    // total TTG
    // If showing total route TTG/ETA, use gSog for calculation

    wxString tttg_s;
    wxTimeSpan tttg_span;
    float tttg_sec;
    if( VMG > 0. ) {
        tttg_sec = ( trng / sog ) * 3600.;
        tttg_span = wxTimeSpan::Seconds( (long) tttg_sec );
        //Show also #days if TTG > 24 h
        tttg_s = tttg_sec > SECONDS_PER_DAY ? 
            tttg_span.Format(_("%Dd %H:%M")) : tttg_span.Format("%H:%M:%S");
    } else {
        tttg_span = wxTimeSpan::Seconds( 0 );
        tttg_s = _T("---");
    }

    pTTTG->SetAValue( tttg_s );

    //                total ETA to be shown on XTE panel
    wxDateTime dtnow, eta;
    dtnow.SetToCurrent();
    eta = dtnow.Add( tttg_span );
    wxString seta;

    if (VMG > 0.) {
        // Show date, e.g. Feb 15, if TTG > 24 h
        seta = (tttg_sec > SECONDS_PER_DAY) ?
            eta.Format(_T("%b %d %H:%M")) : eta.Format(_T("%H:%M"));
    } else {
        seta = _T("---");
    }
    pETA->SetAValue( seta );

    pXTE->Refresh();
    pBRG->Refresh();
    pRNG->Refresh();
    pTTG->Refresh();
    pVMG->Refresh();
    pETA->Refresh();
    pTRNG->Refresh();
    pTTTG->Refresh();
    pCDI->Refresh();
}

void ConsoleCanvas::ShowWithFreshFonts( void )
{
    UpdateFonts();
    FitPane();
}

void ConsoleCanvas::UpdateFonts( void )
{
    for( Row &row : m_rows )
        row.window->RefreshFonts();
    for( ConsoleButton *button : { m_menuButton, pDeactivate } )
        if( button )
            button->RefreshFonts();
}

//------------------------------------------------------------------------------
//    AnnunText Implementation
//------------------------------------------------------------------------------
BEGIN_EVENT_TABLE(AnnunText, wxWindow)
EVT_PAINT(AnnunText::OnPaint)
EVT_MOUSE_EVENTS ( AnnunText::MouseEvent )
END_EVENT_TABLE()

AnnunText::AnnunText( wxWindow *parent, wxWindowID id, const wxString& LegendElement,
        const wxString& ValueElement, const wxString& label, const wxString& sample, const wxString& longest ) :
        wxWindow( parent, id, wxDefaultPosition, wxDefaultSize,
                  wxNO_BORDER | wxFULL_REPAINT_ON_RESIZE )
{
    m_label = label;
    m_value = _T("---");
    m_sample = sample;
    m_longest = longest;
    m_bOneLine = false;

    m_LegendTextElement = LegendElement;
    m_ValueTextElement = ValueElement;

    SetBackgroundStyle( wxBG_STYLE_PAINT );   // all drawing done in OnPaint
    m_backBrush = *wxBLACK_BRUSH;
    m_ink = *wxWHITE;

    RefreshFonts();
}

AnnunText::~AnnunText()
{
}
void AnnunText::MouseEvent( wxMouseEvent& event )
{
    if( event.RightDown() ) {
#ifdef __OCPN__ANDROID__
        wxContextMenuEvent cevt;
        cevt.SetPosition( event.GetPosition());

        ConsoleCanvas *ccp = dynamic_cast<ConsoleCanvas*>(GetParent());
        if(ccp)
            ccp->OnContextMenu( cevt );
#else
        // desktop: the native context menu event reaches ConsoleCanvas
        event.Skip();
#endif
    }
    else if( event.LeftDown() ) {
        ConsoleCanvas *ccp = dynamic_cast<ConsoleCanvas*>(GetParent());
        if(ccp)
            ccp->TogglePage();
    }
    
}

void AnnunText::CalculateMinSize( void )
{
    //    Calculate the minimum required size of the window based on text size

    int wl = 50;            // reasonable defaults?
    int hl = 20;
    int wv = 50;
    int hv = 20;

    if (m_labelFont.IsOk())
        GetTextExtent( m_label, &wl, &hl, NULL, NULL, &m_labelFont );
    if (m_valueFont.IsOk())
        GetTextExtent( m_sample, &wv, &hv, NULL, NULL, &m_valueFont );
    int wlong = wv, h;
    if (m_valueFont.IsOk())
        GetTextExtent( m_longest, &wlong, &h, NULL, NULL, &m_valueFont );

    const int left = (int)(5 * APR_GetUIScale());
    m_twoLines = wxSize( left + wxMax( wl, wv ) + 2, (int) ( ( hl + hv ) * 1.2 ) );
    m_oneLine = wxSize( left + wl + hl + wxMax( wv, wlong * 3 / 4 ) + 2, (int) ( wxMax( hl, hv ) * 1.2 ) );
}

void AnnunText::SetColorScheme( PI_ColorScheme cs )
{
    m_ink = InkFor( cs );
    Refresh();
}

void AnnunText::RefreshFonts()
{
    // Use OpenCPN's font manager: honours the user's font settings and
    // OpenCPN's dpi / Android scaling. The element names are OpenCPN's own
    // ("Console Legend" / "Console Value"), so look them up untranslated in
    // OpenCPN's catalog, not the plugin's.
    wxFont *f = GetOCPNScaledFont_PlugIn(wxGetTranslation(m_LegendTextElement), 0);
    if (f && f->IsOk())
        m_labelFont = *f;
    else
        m_labelFont = wxFont(wxFontInfo(wxRound(10 * APR_GetUIScale())));

    f = GetOCPNScaledFont_PlugIn(wxGetTranslation(m_ValueTextElement), 0);
    if (f && f->IsOk())
        m_valueFont = *f;
    else
        m_valueFont = wxFont(wxFontInfo(wxRound(18 * APR_GetUIScale())));

    CalculateMinSize();
}

void AnnunText::SetLegendElement( const wxString &element )
{
    m_LegendTextElement = element;
}

void AnnunText::SetValueElement( const wxString &element )
{
    m_ValueTextElement = element;
}

void AnnunText::SetALabel( const wxString &l )
{
    m_label = l;
}

void AnnunText::SetAValue( const wxString &v )
{
    m_value = v;
}

void AnnunText::OnPaint( wxPaintEvent& event )
{
    // wxAutoBufferedPaintDC double-buffers only where the platform does not
    // already (MSW); GTK, macOS and Qt (Android) draw directly. Requires
    // wxBG_STYLE_PAINT, set in the constructor.
    wxAutoBufferedPaintDC dc( this );

    int sx, sy;
    GetClientSize( &sx, &sy );
    if( sx <= 0 || sy <= 0 )
        return;

    dc.SetBackground( m_backBrush );
    dc.Clear();

    dc.SetFont( m_labelFont );
    dc.SetTextForeground( m_ink );
    int w, h, hl;
    const int left = (int)(5 * APR_GetUIScale());
    dc.GetTextExtent( m_label, &w, &hl );
    const int room = sx - 2 - ( m_bOneLine ? left + w + hl / 2 : left );
    dc.DrawText( m_label, left, m_bOneLine ? ( sy - hl ) / 2 : 2 );

    dc.SetFont( m_valueFont );
    // Not the spaces that UpdateRouteData() puts in front
    const wxString value = m_value.Strip( wxString::both );
    dc.GetTextExtent( value, &w, &h );
    if( w > room && room > 0 ) {
        wxFont smaller = m_valueFont;
        smaller.SetPointSize( wxMax( 6, m_valueFont.GetPointSize() * room / w ) );
        dc.SetFont( smaller );
        dc.GetTextExtent( value, &w, &h );
    }
    dc.DrawText( value, sx - w - 2, m_bOneLine ? ( sy - h ) / 2 : sy - h - 2 );
}
//------------------------------------------------------------------------------
//    ConsoleButton Implementation
//------------------------------------------------------------------------------
ConsoleButton::ConsoleButton( wxWindow *parent, const wxString &label,
                              std::function<void()> pressed )
    : wxWindow( parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                wxNO_BORDER | wxFULL_REPAINT_ON_RESIZE ),
      m_label( label ), m_pressed( pressed ), m_ink( *wxWHITE ), m_bOn( true ),
      m_bDown( false )
{
    SetBackgroundStyle( wxBG_STYLE_PAINT );
    Bind( wxEVT_PAINT, &ConsoleButton::OnPaint, this );
    // Later, not inside the event: it may hide this button or the console
#ifdef OWN_TITLE_ROW
    android_dialog::OnTap( this, [this]() { CallAfter( [this]() { m_pressed(); } ); } );
#else
    auto down = [this]( wxMouseEvent & ) { m_bDown = true; Refresh(); };
    Bind( wxEVT_LEFT_DOWN, down );
    Bind( wxEVT_LEFT_DCLICK, down );
    Bind( wxEVT_LEAVE_WINDOW, [this]( wxMouseEvent & ) { m_bDown = false; Refresh(); } );
    Bind( wxEVT_LEFT_UP, [this]( wxMouseEvent & ) {
        if( m_bDown )
            CallAfter( [this]() { m_pressed(); } );
        m_bDown = false;
        Refresh();
    } );
#endif
    RefreshFonts();
}

void ConsoleButton::SetText( const wxString &label )
{
    m_label = label;
    RefreshFonts();
}

void ConsoleButton::RefreshFonts()
{
    const wxFont *f = GetOCPNScaledFont_PlugIn( wxS("Dialog"), 0 );
    m_font = f && f->IsOk() ? *f : wxFont( wxFontInfo( wxRound( 10 * APR_GetUIScale() ) ) );
    int w, h;
    GetTextExtent( m_label, &w, &h, NULL, NULL, &m_font );
#ifdef OWN_TITLE_ROW    // for a finger
    SetMinSize( wxSize( w + h, h * 9 / 5 ) );
#else
    SetMinSize( wxSize( w + h * 3 / 4, h * 3 / 2 ) );
#endif
    Refresh();
}

void ConsoleButton::OnPaint( wxPaintEvent &event )
{
    wxAutoBufferedPaintDC dc( this );
    const wxSize size = GetClientSize();
    dc.SetBackground( *wxBLACK_BRUSH );
    dc.Clear();

    // The parts of the ink's brightness for face and border
    auto part = [this]( double p ) {
        return wxColour( (unsigned char)( m_ink.Red() * p ), (unsigned char)( m_ink.Green() * p ),
                         (unsigned char)( m_ink.Blue() * p ) );
    };
    dc.SetPen( wxPen( part( m_bOn ? .6 : .3 ) ) );
    dc.SetBrush( wxBrush( part( !m_bOn ? 0 : m_bDown ? .45 : .2 ) ) );
    dc.DrawRoundedRectangle( 0, 0, size.x, size.y, wxMin( size.x, size.y ) / 6.0 );
    dc.SetFont( m_font );
    dc.SetTextForeground( m_bOn ? m_ink : part( .6 ) );
    int w, h;
    dc.GetTextExtent( m_label, &w, &h );
    dc.DrawText( m_label, ( size.x - w ) / 2, ( size.y - h ) / 2 );
}

//------------------------------------------------------------------------------
//    CDI Implementation
//------------------------------------------------------------------------------
BEGIN_EVENT_TABLE(CDI, wxWindow)
EVT_PAINT(CDI::OnPaint)
EVT_MOUSE_EVENTS ( CDI::MouseEvent )
END_EVENT_TABLE()

CDI::CDI( wxWindow *parent, wxWindowID id, long style, const wxString& name ) :
        wxWindow( parent, id, wxDefaultPosition, wxDefaultSize,
                  style | wxFULL_REPAINT_ON_RESIZE, name )

{
    // safe defaults so a paint before SetColorScheme() cannot crash
    SetBackgroundStyle( wxBG_STYLE_PAINT );   // all drawing done in OnPaint
    m_backBrush = *wxBLACK_BRUSH;
    m_roadBrush = *wxLIGHT_GREY_BRUSH;
    m_roadPen = *wxBLACK_PEN;
    // Can be made lower than its natural height, but not useless
    SetMinSize( wxSize( 10, NaturalHeight() * 2 / 5 ) );
}

int CDI::NaturalHeight()
{
    return (int)(150 * APR_GetUIScale());
}

void CDI::MouseEvent( wxMouseEvent& event )
{
    if( event.RightDown() ) {
#ifdef    __OCPN__ANDROID__
//        qDebug() << "right down";
         
        wxContextMenuEvent cevt;
        cevt.SetPosition( event.GetPosition());
        
        ConsoleCanvas *ccp = dynamic_cast<ConsoleCanvas*>(GetParent());
        if(ccp)
            ccp->OnContextMenu( cevt );
#else
        event.Skip();   // desktop: native context menu event reaches ConsoleCanvas
#endif
    }
    else if( event.LeftDown() ) {
        ConsoleCanvas *ccp = dynamic_cast<ConsoleCanvas*>(GetParent());
        if(ccp)
            ccp->TogglePage();
    }
}

void CDI::SetColorScheme( PI_ColorScheme cs )
{
    wxColour c;
    if( GetGlobalColor( _T("DILG2"), &c ) && c.IsOk() )
        m_backBrush = wxBrush( c, wxBRUSHSTYLE_SOLID );
    if( GetGlobalColor( _T("DILG1"), &c ) && c.IsOk() )
        m_roadBrush = wxBrush( c, wxBRUSHSTYLE_SOLID );
    if( GetGlobalColor( _T("CHBLK"), &c ) && c.IsOk() )
        m_roadPen = wxPen( c, wxMax(1, (int)APR_GetUIScale()), wxPENSTYLE_SOLID );
}

void CDI::OnPaint( wxPaintEvent& event )
{
    wxAutoBufferedPaintDC mdc( this );   // see AnnunText::OnPaint

    int sx, sy;
    GetClientSize( &sx, &sy );
    if( sx <= 0 || sy <= 0 )
        return;

    mdc.SetBackground( m_backBrush );
    mdc.Clear();

    const double s = APR_GetUIScale();
    int xp = sx / 2;
    int yp = sy * 9 / 10;

    int path_length = sy * 3;
    int pix_per_xte = (int)(120 * s);

    double sog, cog, brg, xte;
    ConsoleCanvas *ccp = dynamic_cast<ConsoleCanvas*>(GetParent());
    if(ccp && ccp->IsActive() && ccp->m_pi.GetConsoleInfo(sog, cog, brg, xte, 0, 0) &&
       !isnan(brg) && !isnan(cog) && !isnan(xte)) {
        double angle = 90 - ( brg - cog );

        double dy = path_length * sin( angle * M_PI / 180. );
        double dx = path_length * cos( angle * M_PI / 180. );

        double ddy = pix_per_xte * xte * sin( ( 90 - angle ) * M_PI / 180. );
        double ddx =  pix_per_xte * xte * cos( ( 90 - angle ) * M_PI / 180. );

        int ddxi = (int) ddx;
        int ddyi = (int) ddy;

        int xc1 = xp - (int) ( dx / 2 ) + ddxi;
        int yc1 = yp + (int) ( dy / 2 ) + ddyi;
        int xc2 = xp + (int) ( dx / 2 ) + ddxi;
        int yc2 = yp - (int) ( dy / 2 ) + ddyi;

        wxPoint road[4];

        int road_top_width = (int)(10 * s);
        int road_bot_width = (int)(40 * s);

        road[0].x = xc1 - (int) ( road_bot_width * cos( ( 90 - angle ) * M_PI / 180. ) );
        road[0].y = yc1 - (int) ( road_bot_width * sin( ( 90 - angle ) * M_PI / 180. ) );

        road[1].x = xc2 - (int) ( road_top_width * cos( ( 90 - angle ) * M_PI / 180. ) );
        road[1].y = yc2 - (int) ( road_top_width * sin( ( 90 - angle ) * M_PI / 180. ) );

        road[2].x = xc2 + (int) ( road_top_width * cos( ( 90 - angle ) * M_PI / 180. ) );
        road[2].y = yc2 + (int) ( road_top_width * sin( ( 90 - angle ) * M_PI / 180. ) );

        road[3].x = xc1 + (int) ( road_bot_width * cos( ( 90 - angle ) * M_PI / 180. ) );
        road[3].y = yc1 + (int) ( road_bot_width * sin( ( 90 - angle ) * M_PI / 180. ) );

        mdc.SetBrush( m_roadBrush );
        mdc.SetPen( m_roadPen );
        mdc.DrawPolygon( 4, road, 0, 0, wxODDEVEN_RULE );

///        mdc.DrawLine( xc1, yc1, xc2, yc2 );

        mdc.DrawLine( 0, yp, sx, yp );
        mdc.DrawCircle( xp, yp, (int)(6 * s) );
        mdc.DrawLine( xp, yp + (int)(5 * s), xp, yp - (int)(5 * s) );
    }
}

