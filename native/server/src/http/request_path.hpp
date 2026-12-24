// Domain: http-api
#pragma once
#include <string>
#include <string_view>

namespace memoria::server::http {

//Hono の c.req.path と同じ、記録に使うパス。%xx は decodeURI と同じ規則で読める文字に戻し、戻せない列はそのまま残す
[[nodiscard]] std::string display_path(std::string_view raw_path);

}
