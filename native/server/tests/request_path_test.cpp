// Domain: http-api
#include "http/request_path.hpp"

#include "test.hpp"

using memoria::server::http::display_path;

//期待値は Hono の getPath (decodeURI) の出力
TEST(display_path_decodes, "記録のパス: 読める文字に戻し、区切りと壊れた列は残す") {
	CHECK_STR(display_path("/api/%E6%97%A5%E8%A8%98"), "/api/日記");
	CHECK_STR(display_path("/a%2Fb%3Fc%25d%20e"), "/a%2Fb%3Fc%25d e");
	CHECK_STR(display_path("/%E6%97/%zz%"), "/%E6%97/%zz%");
	CHECK_STR(display_path("/a\xFF\xE6\x97\xA5"), "/a\xEF\xBF\xBD日");		//バイトのまま届いたもの
}
