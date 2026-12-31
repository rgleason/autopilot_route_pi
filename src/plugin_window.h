// Windows of the plugin that have to be gone before OpenCPN unloads it, at once
// after DeInit(). Destroy() only marks a window, to be deleted later: OpenCPN then
// calls code that is not there any more, and crashes. From statusbar_pi.

#ifndef PLUGIN_WINDOW_H_
#define PLUGIN_WINDOW_H_

#include <wx/dialog.h>

// Hides a window that will be deleted, and gives the focus to its parent
void HideWindow(wxDialog* window);

// Deletes a window now, with all that is in it. It must not be modal, and not be
// called from an event of the window itself.
void DeleteNow(wxDialog* window);

#endif  // PLUGIN_WINDOW_H_
