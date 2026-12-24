// Domain: service-runtime
#pragma once
//WebPush の送り手の鍵 (VAPID)。変わると端末の購読がすべて無効になるので、一度作ったものを使い続ける
#include <filesystem>

#include <portus/log.hpp>
#include <portus/push.hpp>

#include "config.hpp"

namespace memoria::server::push {

//環境変数 VAPID_PUBLIC_KEY と VAPID_PRIVATE_KEY → <data>/vapid.json の順。どちらも無ければ作って vapid.json に置く。
//読めない・形の違う鍵は例外 (黙って作り直すと、購読が無効になる)
[[nodiscard]] portus::VapidKeys load_or_create_vapid_keys(const std::filesystem::path& data_dir, const EnvLookup& env, const portus::Logger& log);

}
