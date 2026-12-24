# transit — 電車の乗車の記録

乗った電車を残し、位置の記録から乗車を見つける。正本は `native/server/src/transit/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/transit/rides`) |
| `waitMs` | 1000 |

## transit.config.read

| 項目 | 内容 |
|---|---|
| 目的 | 駅の検索に使う地図の鍵があるかを読む |
| 口 | `GET /api/transit/config` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200 { hasKey, source: "maps.api_key" }`。鍵の値は返さない。

| 入力・状況 | 期待結果 |
|---|---|
| 鍵が無い | `hasKey: false` |

## transit.station.suggest

| 項目 | 内容 |
|---|---|
| 目的 | 駅の名前の候補を、Google に聞く |
| 口 | `GET /api/transit/stations` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |
| `waitMs` | 10000。Google の Places に 1 回聞く。今の待ちは 15 秒なので、9 秒へ縮める |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `q` | 文字列 | 任意 | 空なら聞かずに空の一覧 |

成功は `200 { items: { code, name, secondary? }[] }`。`code` は `place_id:…`。1 回ごとに Google の利用料がかかることがある。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 502 `maps.api_key 未設定 …` | 0 | 鍵が無い | 設定で鍵を入れる |
| 502 `places autocomplete: …` | 1 | Google の失敗 | 時間を置く |

| 入力・状況 | 期待結果 |
|---|---|
| `q` が空 | `{ items: [] }` |

## transit.station.search

| 項目 | 内容 |
|---|---|
| 目的 | 中に持っている駅の表から探す |
| 口 | `GET /api/transit/stations/local` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `q` | 文字列 | 任意 | 空なら空の一覧 |
| `lat`、`lon` | 数 | 任意 | 近い順に並べる。省くと最後の位置の記録 |
| `limit` | 数 | 任意 | 既定 20、1〜50 |

成功は `200 { items: { name, prefecture, lines, lat, lon, is_terminal, … }[], gps_source }`。`gps_source` は `query`、`gps`、null。

| 入力・状況 | 期待結果 |
|---|---|
| 位置の記録が無い | `gps_source: null`、名前の順 |

## transit.ride.list

| 項目 | 内容 |
|---|---|
| 目的 | 乗車の記録を見る |
| 口 | `GET /api/transit/rides` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date` | `YYYY-MM-DD` | 任意 | あればその日の全部 |
| `limit` | 数 | 任意 | 既定 50、最大 200。負の数は上限なしになるので、1 以上に寄せるように直す |

成功は `200 { items: RideRow[] }`。`RideRow` は `id, recorded_at, from_station, to_station, line_name, train_type, departure_at, arrival_at, duration_min, fare_yen, from_lat, from_lon, arrival_lat, arrival_lon, transfer_count, segments, notes, detected_from_gps, max_speed_kmh`。

| 入力・状況 | 期待結果 |
|---|---|
| `date=2026-12-24` | その日の分 |

## transit.ride.create

| 項目 | 内容 |
|---|---|
| 目的 | 乗車を残す |
| 口 | `POST /api/transit/rides` |
| 副作用 | 行を足す |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `from_station`、`to_station` | 文字列 | 必須 | 空でない |
| そのほか | `RideRow` の項目 | 任意 | `id` と `recorded_at` を除く |

成功は `201 { id }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `from_station / to_station required` | 0 | 駅が無い | 入れる |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ内容を 2 回 | 2 行できる |

## transit.ride.detect

| 項目 | 内容 |
|---|---|
| 目的 | 位置の記録から、乗車を見つけて残す |
| 口 | `POST /api/transit/detect` |
| 副作用 | 見つけた乗車を足す。前に見つけたものは飛ばす |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `since` (query) | ISO 8601 の UTC | 任意 | 既定は 24 時間前。下限が無いので、30 日前までに寄せるように直す |

成功は `200 { scanned, windows, inserted, station_resolved, skipped_dup }`。裏でも決まった間隔で同じことをしている。

| 入力・状況 | 期待結果 |
|---|---|
| 2 回続けて呼ぶ | 2 回目は `inserted: 0` |

## transit.ride.delete

| 項目 | 内容 |
|---|---|
| 目的 | 乗車の記録を消す |
| 口 | `DELETE /api/transit/rides/{id}` |
| 副作用 | 行を消す |

要求の項目は無い。

成功は `200 { deleted }`。無い番号なら 0。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 数でない | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| 2 回目 | `deleted: 0` |
