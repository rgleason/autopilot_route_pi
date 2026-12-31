// A number for Android that is large enough for a finger: it can be typed, and
// has a - and a + button at its sides. A button that is held down goes on
// counting, faster and faster. From statusbar_pi's touch_controls.

#ifndef TOUCH_NUMBER_H_
#define TOUCH_NUMBER_H_

#include "android_dialog.h"

#ifdef OWN_TITLE_ROW

#include <wx/timer.h>

namespace android_dialog {

class TouchNumber : public TouchControl {
public:
  TouchNumber(wxWindow* parent, int value, int min, int max);
  int GetValue() const { return m_value; }
  void SetValue(int value);

private:
  class Button;

  void Press(int direction);
  void Release();
  void Step();

  wxTextCtrl* m_text;
  wxTimer m_timer;
  wxLongLong m_released;
  int m_value, m_min, m_max;
  int m_direction;
  int m_repeats;
};

}  // namespace android_dialog

#endif  // OWN_TITLE_ROW

#endif  // TOUCH_NUMBER_H_
