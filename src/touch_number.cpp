// A number for a finger: see touch_number.h

#include "touch_number.h"

#ifdef OWN_TITLE_ROW

namespace android_dialog {

class TouchNumber::Button : public TouchControl {
public:
  Button(TouchNumber* parent, int direction)
      : TouchControl(parent), m_direction(direction), m_pressed(false) {
    const int h = LineHeight();
    SetMinSize(wxSize(8 * h / 5, 5 * h / 4));
    Bind(wxEVT_PAINT, &Button::OnPaint, this);
    OnPress(
        this,
        [this, parent]() {
          SetPressed(true);
          parent->Press(m_direction);
        },
        [this, parent]() {
          parent->Release();
          SetPressed(false);
        });
  }

private:
  void SetPressed(bool pressed) {
    m_pressed = pressed;
    RepaintNow(this);
  }

  // The - or + is drawn: the characters are small in many fonts
  void OnPaint(wxPaintEvent&) {
    wxPaintDC dc(this);
    const Colours c = OpenCPNColours();
    const wxSize size = GetClientSize();
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(c.back));
    dc.DrawRectangle(0, 0, size.x, size.y);
    const int h = LineHeight(), line = wxMax(1, h / 12);
    dc.SetPen(wxPen(Mix(c.back, c.text, 0.5), line));
    dc.SetBrush(wxBrush(Mix(c.field, c.text, m_pressed ? 0.35 : 0.1)));
    dc.DrawRoundedRectangle(line / 2, line / 2, size.x - line, size.y - line,
                            h / 4);
    const int length = 3 * h / 5, thick = wxMax(2, h / 8);
    const wxPoint middle(size.x / 2, size.y / 2);
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(c.text));
    dc.DrawRectangle(middle.x - length / 2, middle.y - thick / 2, length,
                     thick);
    if (m_direction > 0)
      dc.DrawRectangle(middle.x - thick / 2, middle.y - length / 2, thick,
                       length);
  }

  int m_direction;
  bool m_pressed;
};

TouchNumber::TouchNumber(wxWindow* parent, int value, int min, int max)
    : TouchControl(parent), m_released(0), m_value(value), m_min(min),
      m_max(max), m_direction(0), m_repeats(0) {
  const int h = LineHeight();
  Button* less = new Button(this, -1);
  m_text = new wxTextCtrl(this, wxID_ANY, wxString::Format("%d", value),
                          wxDefaultPosition, wxDefaultSize, wxTE_CENTRE);
  // Room for the longest number
  const int width = wxMax(TextSize(wxString::Format("%d", min)).x,
                          TextSize(wxString::Format("%d", max)).x);
  m_text->SetMinSize(wxSize(width + 4 * h / 5, 5 * h / 4));
  Button* more = new Button(this, 1);
  wxBoxSizer* sizer = new wxBoxSizer(wxHORIZONTAL);
  sizer->Add(less, 0, wxEXPAND);
  sizer->Add(m_text, 1, wxEXPAND | wxLEFT | wxRIGHT, wxMax(2, h / 6));
  sizer->Add(more, 0, wxEXPAND);
  SetSizer(sizer);
  SetMinSize(sizer->CalcMin());

  Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
    wxPaintDC dc(this);
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(OpenCPNColours().back));
    dc.DrawRectangle(GetClientSize());
  });
  m_text->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
    // While it is being typed the number can be incomplete
    long typed;
    if (m_text->GetValue().ToLong(&typed) && typed >= m_min && typed <= m_max)
      m_value = (int)typed;
  });
  m_text->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& event) {
    event.Skip();
    // Show what is used, if what was typed is not a possible number
    long typed;
    if (!m_text->GetValue().ToLong(&typed) || typed != m_value)
      SetValue(m_value);
  });
  m_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
    m_repeats++;
    Step();
    if (m_repeats == 1) m_timer.Start(90);
  });
}

void TouchNumber::SetValue(int value) {
  m_value = wxMax(m_min, wxMin(value, m_max));
  m_text->ChangeValue(wxString::Format("%d", m_value));
}

void TouchNumber::Press(int direction) {
  m_timer.Stop();
  // One touch can arrive twice, as a touch and as a mouse click
  if (wxGetLocalTimeMillis() - m_released < 100) return;
  m_direction = direction;
  m_repeats = 0;
  Step();
  m_timer.StartOnce(450);
}

void TouchNumber::Release() {
  m_timer.Stop();
  m_released = wxGetLocalTimeMillis();
}

void TouchNumber::Step() {
  const int by = m_repeats < 10 ? 1 : m_repeats < 30 ? 5 : 25;
  const int before = m_value;
  SetValue(m_value + m_direction * by);
  if (m_value != before) RepaintNow(m_text);
}

}  // namespace android_dialog

#endif  // OWN_TITLE_ROW
