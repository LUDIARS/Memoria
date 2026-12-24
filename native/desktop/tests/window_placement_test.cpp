// Domain: plugin-framework
//窓の大きさの覚え
#include <optional>
#include <string>
#include <vector>

#include "test.hpp"
#include "window_placement.hpp"

using namespace memoria::desktop;

namespace {

const Screen kMain{ { 0, 0, 1920, 1040 }, 96 };
const Screen kRight{ { 1920, 0, 3840, 2080 }, 192 };

}

TEST(desktop_placement_first, "デスクトップ版: 初めては 1440x900 を真ん中に。画面が小さければ収まる大きさに") {
	CHECK(placement_on({ kMain }, std::nullopt) == (WindowPlacement{ { 240, 70, 1440, 900 }, 96, false }));
	CHECK(placement_on({ kRight }, std::nullopt).rect == (WindowRect{ 2400, 140, 2880, 1800 }));
	CHECK(placement_on({ Screen{ { 0, 0, 1280, 720 }, 96 } }, std::nullopt).rect == (WindowRect{ 0, 0, 1280, 720 }));
}

TEST(desktop_placement_saved, "デスクトップ版: 覚えた大きさは、書いて読んでも同じ") {
	const WindowPlacement saved{ { -8, 12, 1200, 800 }, 120, true };
	CHECK(read_placement(write_placement(saved)) == saved);
	for (const char* odd : { "", "{}", "[]", R"({"left":0,"top":0,"width":0,"height":1,"dpi":96})", R"({"left":0,"top":0,"width":1e9,"height":1,"dpi":96})", R"({"left":0.5,"top":0,"width":9,"height":1,"dpi":96})",
			 R"({"left":0,"top":0,"width":9,"height":1,"dpi":0})", R"({"left":"0","top":0,"width":9,"height":1,"dpi":96})" }) {
		CHECK(!read_placement(odd));
	}
}

TEST(desktop_placement_fits, "デスクトップ版: 画面が変わっても、つかめる所に出る") {
	const WindowPlacement plain{ { 100, 50, 1200, 800 }, 96, false };
	CHECK(placement_on({ kMain, kRight }, plain) == plain);
	//画面を外した
	const WindowPlacement away{ { 2000, 50, 1200, 800 }, 96, true };
	const WindowPlacement moved = placement_on({ kMain }, away);
	CHECK(moved.rect == (WindowRect{ 240, 70, 1440, 900 }) && moved.is_maximized);
	//細かい画面へ移った
	const WindowPlacement finer = placement_on({ kMain, kRight }, away);
	CHECK(finer.rect == (WindowRect{ 2000, 50, 2400, 1600 }) && finer.dpi == 192);
	//小さすぎる・大きすぎる
	CHECK(placement_on({ kMain }, WindowPlacement{ { 0, 0, 10, 10 }, 96, false }).rect == (WindowRect{ 0, 0, 980, 600 }));
	CHECK(placement_on({ kMain }, WindowPlacement{ { 0, 0, 9000, 9000 }, 96, false }).rect == (WindowRect{ 0, 0, 1920, 1040 }));
	//題名の所が画面の上へ出ている
	CHECK(placement_on({ kMain }, WindowPlacement{ { 0, -300, 1200, 800 }, 96, false }).rect == (WindowRect{ 240, 70, 1440, 900 }));
}
