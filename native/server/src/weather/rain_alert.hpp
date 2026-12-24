// Domain: environment-sensing
#pragma once
//雨の知らせ: 30 分ごとに予報を取り、降っているか 6 時間以内に降りそうなら、1 日 1 回だけ知らせる (朝 5 時から夜 10 時まで)
#include <cstdint>
#include <optional>
#include <string>

#include <portus/log.hpp>

#include "push/notice.hpp"
#include "runtime/periodic_task.hpp"
#include "weather/deps.hpp"
#include "weather/forecast.hpp"

namespace memoria::server::weather {

//知らせる中身。雨でなければ nullopt
[[nodiscard]] std::optional<push::Notice> rain_notice(const Forecast& forecast, const std::string& today, std::int64_t now_ms);

//知らせてよい時間か (この PC の時間帯)
[[nodiscard]] bool is_active_hour(std::int64_t now_ms);

class RainAlert {
public:
	RainAlert(WeatherDeps deps, push::Notify notify, portus::Logger log);

	void start();
	void stop() { task_.stop(); }

private:
	void run();

	WeatherDeps deps_;
	push::Notify notify_;
	portus::Logger log_;
	runtime::PeriodicTask task_;		//上のものを使うので最後に置く
};

}
