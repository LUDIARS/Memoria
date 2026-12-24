// Domain: plugin-framework
#pragma once
//窓の大きさと位置を覚え、次に開いた画面に収まるように直す
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace memoria::desktop {

inline constexpr int kPlainDpi = 96;

//画面の座標 (画素)
struct WindowRect {
	int left = 0;
	int top = 0;
	int width = 0;
	int height = 0;

	bool operator==(const WindowRect&) const = default;
};

struct WindowPlacement {
	WindowRect rect;				//最大化していても、元の大きさ
	int dpi = kPlainDpi;			//rect を測ったときの画面の細かさ
	bool is_maximized = false;

	bool operator==(const WindowPlacement&) const = default;
};

//タスクバーを除いた、画面 1 枚の使える所
struct Screen {
	WindowRect area;
	int dpi = kPlainDpi;
};

//形が違うときは nullopt (初めて開いたときと同じ扱いになる)
[[nodiscard]] std::optional<WindowPlacement> read_placement(std::string_view json);
[[nodiscard]] std::string write_placement(const WindowPlacement& placement);

//screens の先頭は主な画面で、1 枚はあること。覚えた窓がどの画面にも掛からなければ (外した画面など)、既定の大きさで主な画面の真ん中に置く
[[nodiscard]] WindowPlacement placement_on(const std::vector<Screen>& screens, const std::optional<WindowPlacement>& saved);

struct WindowSize {
	int width;
	int height;
};
[[nodiscard]] WindowSize smallest_window(int dpi);

}
