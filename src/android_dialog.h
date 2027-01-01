// Dialogs on Android: a header bar, a resize corner, and sizes that follow
// the screen.
//
// Android draws no title bar, so there is nothing to drag and no X to tap,
// and its wxWidgets does not scale fixed fonts and pixel sizes. Everything
// here is sized from OpenCPN's own dialog font, which OpenCPN sets for the
// screen and the user's font settings.
//
// For a test on a desktop, compile with OWN_TITLE_ROW defined.

#ifndef ANDROID_DIALOG_H_
#define ANDROID_DIALOG_H_

#if defined(__OCPN__ANDROID__) && !defined(OWN_TITLE_ROW)
#define OWN_TITLE_ROW
#endif

#ifdef OWN_TITLE_ROW

#include <functional>
#include <vector>

#include <wx/wx.h>

namespace android_dialog {

// The part of the screen for windows: inside OpenCPN's window, so not under
// the status bar or the navigation bar.
wxRect UsableScreen();

// Puts the window at this place and size, or as near as fits on the screen.
void PlaceOnScreen(wxWindow* window, wxRect rect);

// How the header bar and the resize corner act on what they belong to: a
// dialog, or a pane of OpenCPN's wxAuiManager.
struct Frame {
  std::function<wxRect()> rect;                 // on the screen
  std::function<void(const wxPoint&)> move;     // top left corner to here
  std::function<void(const wxSize&)> resize;    // the user asks for this size
  std::function<void()> close;                  // the X
  std::function<void()> changed;                // moving or resizing has ended
  std::function<void()> menu;                   // optional: a menu button
};

// The header bar: drag it to move the window, tap the X at its right end to
// close it.
class TitleRow : public wxPanel {
public:
  TitleRow(wxWindow* parent, const wxString& caption, const Frame& frame);
  void SetCaption(const wxString& caption) { m_text->SetLabel(caption); }
  void SetColours();
  // With all of the caption
  int FullWidth() const;
  // A button with this text, left of the X
  void AddAction(const wxString& label, std::function<void()> tapped);

private:
  void DragTo(wxPoint pos);

  Frame m_frame;
  wxStaticText* m_text;
  wxButton* m_button;
  wxButton* m_menu;
  std::vector<wxButton*> m_actions;
  wxPoint m_start;
};

// The corner to drag for resizing. ink: colour of its lines, by default that of
// OpenCPN's dialog text.
wxWindow* NewResizeGrip(wxWindow* parent, const Frame& frame,
                        const wxColour& ink = wxNullColour);

// Keeps the window from taking drags that are meant for the header bar
void IgnorePan(wxWindow* window);

// Call at the end of DeInit(), after the windows were deleted. Android's
// wxWidgets deletes the Qt part of a window only later, when OpenCPN has
// unloaded the plugin already. What the plugin has added to it to follow a
// finger must be gone by then, or OpenCPN crashes.
void ReleaseTouch();

// Puts a header bar above the dialog's contents and a resize corner below
// them. changed: the user has finished moving or resizing the dialog.
TitleRow* AddTitleRow(wxDialog* dialog,
                      std::function<void()> changed = std::function<void()>());

// Point size for dialogs: a little less than that of OpenCPN's dialog font,
// which is large on a tablet.
int DialogFontSize();

// Gives the window and its controls OpenCPN's dialog font at this size, but
// not the header bar, which stays easy to tap.
void SetTextSize(wxWindow* window, int points);

// Calls these when a finger, or the mouse, is put on the window and is lifted
void OnPress(wxWindow* window, std::function<void()> down,
             std::function<void()> up);

// A control that the plugin draws itself. It sets its own size and handles the
// finger itself, so it does not scroll the page around it.
class TouchControl : public wxPanel {
public:
  TouchControl(wxWindow* parent);
};

// A page that scrolls when its contents do not fit: with the bars, or by
// dragging the contents. With bars of its own, as those of Android's wxWidgets
// do not react to a finger and stay visible when they are not needed.
class ScrolledPage : public wxPanel {
public:
  ScrolledPage(wxWindow* parent);
  // Put the controls and their sizer here
  wxPanel* Contents() const { return m_contents; }
  // Call when the contents have changed their size
  void FitContents();
  // Lets this window, a part of the contents, be dragged to scroll. Not for
  // windows that react to a tap.
  void DragToScroll(wxWindow* window);

private:
  class Bar;
  void ScrollTo(wxPoint offset);

  wxPanel* m_view;  // shows a part of the contents
  wxPanel* m_contents;
  Bar* m_vertical;
  Bar* m_horizontal;
  wxPoint m_offset;
  wxPoint m_start;
  bool m_busy;
};

// Chooses size and style of a font, with two lists. Android's own font dialog
// is hard to use, and has few fonts to choose from.
class FontChoice : public wxPanel {
public:
  FontChoice(wxWindow* parent, const wxFont& font);
  wxFont GetSelectedFont() const;

private:
  wxFont m_font;
  wxChoice* m_size;
  wxChoice* m_style;
};

// A button in the header bar
struct Action {
  wxString label;
  std::function<void()> tapped;
};

// Call at the end of a dialog's constructor: header bar, resize corner, text,
// controls and colours, as large as the contents need and the screen allows.
// A check box does not return its text on Android: give it as its name too.
void SetUpDialog(wxDialog* dialog, const std::vector<ScrolledPage*>& pages =
                                       std::vector<ScrolledPage*>(),
                 const std::vector<Action>& actions = std::vector<Action>());

// Makes the dialog larger, if the page needs to scroll and the screen has room.
// Call when it is shown: only then do Android's controls know their real size.
void GrowToContents(wxDialog* dialog, ScrolledPage* page);

// The face of OpenCPN's dialog font. A font without a face gets an empty name
// on Android, and then Qt takes one that can be very thin.
wxString FontFace();

// Colour for text and lines on the instruments: OpenCPN's is a grey that is hard
// to read on a phone. Black by day, and a grey that is light enough in the dark.
wxColour InstrumentInk();

// How much larger than on a desktop screen things must be drawn here
double ScreenScale();

// Size of a text in OpenCPN's dialog font. Measured with that font itself, as
// Android's wxWidgets can use the smaller system font for a window's own.
wxSize TextSize(const wxString& text);

// Height of a line in that font: the measure for the size of controls
int LineHeight();

// Least size for a control with this text in it, for a finger to hit.
wxSize TouchSize(const wxString& text);

// Width of the scroll bars that StyleControls and StylePane make
int ScrollBarWidth();

// Calls the function when the window is tapped
void OnTap(wxWindow* window, std::function<void()> tapped);

// Paints the window now. A Refresh() has to wait on Android for as long as there
// are other events, such as those of a fast stream of NMEA sentences.
void RepaintNow(wxWindow* window);

// OpenCPN's dialog colours for its current scheme: day, dusk or night
struct Colours {
  wxColour back;   // of the dialog
  wxColour field;  // of boxes and buttons
  wxColour text;
  wxColour bar;    // header bar
};
Colours OpenCPNColours();

// A colour between two others: 0 gives a, 1 gives b
wxColour Mix(const wxColour& a, const wxColour& b, double part);

// For a dialog without colours of its own: OpenCPN's colours, and check
// boxes, radio buttons, scroll bars, number boxes and buttons that are scaled
// with the text. Call again when the colour scheme changes.
void StyleControls(wxDialog* dialog);

// Style for a window with buttons and check boxes on a background of this colour
void StylePane(wxWindow* window, const wxColour& back, const wxColour& text,
               int lineHeight);

}  // namespace android_dialog

#endif  // OWN_TITLE_ROW

#endif  // ANDROID_DIALOG_H_
