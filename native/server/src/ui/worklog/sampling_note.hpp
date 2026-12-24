// Domain: web-frontend
#pragma once
#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::worklog_screen {

//アプリと Steam の記録が両方とも切られているときの案内。settings は /api/activity/settings
[[nodiscard]] Html sampling_note(const portus::Json& settings);

}
