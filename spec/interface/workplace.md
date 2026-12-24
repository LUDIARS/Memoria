# workplace — 作業場所 / 自動チェックイン / セッション API

作業場所の登録と、位置や Wi-Fi から今の場所を当てる口。正本は `native/server/src/workplaces/` と `wifi/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/database/workplace`) |
| `waitMs` | 1000 |

## WorkLocationRow

`id, name, address, latitude, longitude, description, url, tags, wifi_ssids, is_home, radius_m, shareable, shared_at, shared_origin, owner_user_id, owner_user_name, created_at, updated_at`。`is_home` は一つだけが 1 になる。`radius_m` が null のときは、設定 `workplace_match_radius_m` を使う。

## workplace.list

| 項目 | 内容 |
|---|---|
| 目的 | 作業場所を一覧する |
| 口 | `GET /api/work-locations` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit`、`offset` | 数 | 任意 | 既定 200 (最大 500)、0 |

成功は `200 { items: WorkLocationRow[] }`。新しい順。

| 入力・状況 | 期待結果 |
|---|---|
| 無い | `{ items: [] }` |

## workplace.create

| 項目 | 内容 |
|---|---|
| 目的 | 作業場所を足す |
| 口 | `POST /api/work-locations` |
| 副作用 | 行を足す。`is_home` なら、前の自宅の印を外す |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `name` | 文字列 | 必須 | 空白を除いて 1 文字以上 |
| `address`、`description`、`url`、`tags`、`wifi_ssids` | 文字列 | 任意 | 空なら null |
| `latitude`、`longitude`、`radius_m` | 数 | 任意 | `radius_m` は決まった範囲に寄せる |
| `is_home`、`shareable` | 真偽 | 任意 |  |

成功は `201 { location: WorkLocationRow }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `name required` | 0 | 空 | 入れる |

| 入力・状況 | 期待結果 |
|---|---|
| `is_home: true` で足す | 自宅はこの一つだけになる |

## workplace.edit

| 項目 | 内容 |
|---|---|
| 目的 | 作業場所を直す |
| 口 | `PATCH /api/work-locations/{id}` |
| 副作用 | 行を変える |

`workplace.create` と同じ項目のうち、変えたいものだけを送る。

成功は `200 { location: WorkLocationRow }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ radius_m: null }` | 設定の範囲を使う |

## workplace.delete

| 項目 | 内容 |
|---|---|
| 目的 | 作業場所を消す |
| 口 | `DELETE /api/work-locations/{id}` |
| 副作用 | 行を消す |

要求の項目は無い。

成功は `200 { ok: true }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 2 回目 | 404 |

## workplace.place.resolve

| 項目 | 内容 |
|---|---|
| 目的 | 座標から、施設の名前と住所を引く |
| 口 | `POST /api/work-locations/resolve-place` |
| 副作用 | なし。座標を外のサービスへ送る |
| 使う相手 | 今は呼ぶ所が無い |
| `waitMs` | 10000。既定は OpenStreetMap の Nominatim に 1 回聞く。今の待ちが 10 秒なので、9 秒へ縮める。設定 `places.api.url` でほかの API に替えられる |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `latitude`、`longitude` | 数 | 必須 |  |

成功は `200 { name, address, latitude, longitude, raw }`。`name` は 120 文字、`address` は 240 文字で切る。`raw` は `osm_id, type, category`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `latitude+longitude required` | 0 | 数でない | 直す |
| 502 `place api: …`、`place api <番号>` | 1 | 相手の失敗 | 時間を置く |

| 入力・状況 | 期待結果 |
|---|---|
| 海の上 | 502 `place api: empty answer` か、名前が空 |

## workplace.checkin.position

| 項目 | 内容 |
|---|---|
| 目的 | 今の位置から、作業場所を当てて残す |
| 口 | `POST /api/work-locations/checkin` |
| 副作用 | 前の場所と違えば、行動の記録に足す |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `latitude`、`longitude` | 数 | 必須 |  |

成功は `200 { matched, workplace, distance_m, changed, broadcast: null }`。範囲の中で一番近い場所を選ぶ。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `latitude+longitude required` | 0 | 数でない | 直す |
| 403 `workplace_geo disabled` | 0 | 設定 `workplace_geo_enabled` が切れている | 設定で入れる |

| 入力・状況 | 期待結果 |
|---|---|
| 範囲の中に無い | `matched: false, workplace: null` |
| 同じ場所で 2 回 | 2 回目は `changed: false` |

## workplace.checkin.wifi

| 項目 | 内容 |
|---|---|
| 目的 | つないだ Wi-Fi から、作業場所を当てて残す |
| 口 | `POST /api/work-locations/wifi-checkin` |
| 副作用 | 前の場所と違えば、行動の記録に足す |
| 使う相手 | `desktop` (デスクトップの常駐) |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `ssid` | 文字列 | 必須 | 空白を除いて 1 文字以上 |

成功は `200 { matched, workplace, ssid, source, changed, broadcast: null }`。`source` は `wifi`、または有線で自宅とみなしたときの `wired`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `ssid required` | 0 | 空 | 入れる |
| 403 `workplace_geo disabled` | 0 | 設定 `workplace_geo_enabled` が切れている | 設定で入れる |

| 入力・状況 | 期待結果 |
|---|---|
| 知らない Wi-Fi | `matched: false` |

## workplace.session.read

| 項目 | 内容 |
|---|---|
| 目的 | その日、どこにどれだけ居たかを見る |
| 口 | `GET /api/work-sessions` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date` | `YYYY-MM-DD` | 必須 | 端末の日付 |

成功は `200 { date, items, tallies }`。続いた位置を一つの滞在にまとめ、60 分以上のものだけを `items` に入れる。

- `items[]`: `workplace_id, workplace_name, workplace_address, started_at, ended_at, duration_min, points_count, is_home, is_working, activity_counts`
- `tallies`: `home_minutes, workplace_minutes, by_workplace`。60 分より短い滞在も数える。位置の記録か、座標のある作業場所が無い日は、`tallies` が無い。空の値を返すように直す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `date=YYYY-MM-DD required` | 0 | 形が違う | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| 位置の記録が無い日 | `{ date, items: [] }` |

## wifi.current.read

| 項目 | 内容 |
|---|---|
| 目的 | この端末が今つないでいる Wi-Fi と、当てはまる作業場所を見る |
| 口 | `GET /api/wifi/current` |
| 副作用 | なし |
| 使う相手 | `browser` (画面 `/ui/worklog/tracks`) |
| `waitMs` | 10000。端末の Wi-Fi の命令を 1 回動かす。今の上限が 10 秒なので、2 秒へ縮める |

要求の項目は無い。

成功は `200 { supported, ssid, bssid, platform, wired, workplace: { id, name } か null, source }`。設定 `workplace_geo_enabled` が切れているときは `{ supported: false, reason: "workplace_geo disabled" }`。

| 入力・状況 | 期待結果 |
|---|---|
| 有線だけ | `ssid: null, wired: true`。自宅が登録してあれば `source: "wired"` |
