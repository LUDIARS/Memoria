# weather — 天気の予報と、雨の判定

一つの予報 (Open-Meteo) を見る口と、複数の予報を突き合わせて雨を判定する口。正本は `native/server/src/weather/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/database/weather`) |
| `waitMs` | 1000 |

## 場所の決まり

`lat` と `lon` の query が両方とも数なら、その場所。無ければ、設定した場所 (`fixed`)、最後の位置の記録 (`gps`) の順に使う。

## 形

- `Forecast`: `lat, lon, timezone, current, hourly, daily`。`hourly` は `time, temperature, precipitation, precipitation_probability, weather_code`、`daily` は `time, weather_code, temperature_max, temperature_min, precipitation_sum, sunrise, sunset` の配列。
- `Card`: `date, lat, lon, fetched_at, source, forecast, summary`。`summary` は `date, icon, label, temp_max, temp_min, precipitation_sum, is_raining_now, next_rain_start` など。`source` は `query`、`fixed`、`gps`、`cache`。
- `EnsembleHour`: `hour, votesRain, votesTotal, agreement, avgPop, maxPrecipMm, agreeSources`。

## weather.today.read

| 項目 | 内容 |
|---|---|
| 目的 | 今日の天気を見る |
| 口 | `GET /api/weather/today` |
| 副作用 | 30 分より古ければ取りに行き、控えに足す |
| `waitMs` | 10000。控えが古いときだけ、Open-Meteo に 1 回、9 秒まで聞く |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `lat`、`lon` (query) | 数 | 任意 | 「場所の決まり」のとおり |
| `force` (query) | `1` | 任意 | 控えを使わない |

成功は `200` で `Card`。控えがあれば、`lat` と `lon` に関わらず、その日の最後の控えを返す。場所を変えたら `force=1` を付ける。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `weather feature disabled` | 0 | 設定 `weather_enabled` が切れている | 設定で入れる |
| 400 `no location available — …` | 0 | 場所が分からない | 場所を設定する |
| 502 `fetch failed: …` | 1 | Open-Meteo の失敗 | 時間を置く |

| 入力・状況 | 期待結果 |
|---|---|
| 30 分以内にもう一度 | `source: "cache"` |
| Open-Meteo が止まっている | 502。古い控えがあっても返さない |

## weather.forecast.read

| 項目 | 内容 |
|---|---|
| 目的 | 場所を決めて、予報を見る。控えは残さない |
| 口 | `GET /api/weather/forecast` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |
| `waitMs` | 10000。`weather.today.read` と同じ |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `lat`、`lon` (query) | 数 | 必須 | 両方が要る。範囲は確かめない |

成功は `200 { forecast, summary }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `weather feature disabled` | 0 | 設定 `weather_enabled` が切れている | 設定で入れる |
| 400 `lat and lon required` | 0 | 数でない | 直す |
| 502 `fetch failed: …` | 1 | Open-Meteo の失敗 | 時間を置く |

| 入力・状況 | 期待結果 |
|---|---|
| `lat=x` | 400 |

## weather.snapshot.read

| 項目 | 内容 |
|---|---|
| 目的 | その日の最後の控えを見る。日記に使う |
| 口 | `GET /api/weather/snapshot/{date}` |
| 副作用 | なし |
| 使う相手 | `browser` (画面 `/ui/diary`) |

要求の項目は無い。

成功は `200` で `Card` (`source` は無い)。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid date` | 0 | `YYYY-MM-DD` でない | 直す |
| 404 `no snapshot` | 0 | その日の控えが無い | 天気の欄を出さない |

| 入力・状況 | 期待結果 |
|---|---|
| 控えの無い日 | 404 |

## weather.snapshot.latest

| 項目 | 内容 |
|---|---|
| 目的 | 一番新しい控えを見る |
| 口 | `GET /api/weather/latest` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200` で `Card` (`source` は無い)。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `no snapshot` | 0 | 控えが無い | `weather.today.read` を呼ぶ |

| 入力・状況 | 期待結果 |
|---|---|
| 一度も取っていない | 404 |

## weather.config.read

| 項目 | 内容 |
|---|---|
| 目的 | 場所の設定を読む |
| 口 | `GET /api/weather/config` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { fixed_lat, fixed_lon, rain_alert_enabled }`。場所は数か null。

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定していない | 場所は null |

## weather.config.edit

| 項目 | 内容 |
|---|---|
| 目的 | 場所の設定を変える |
| 口 | `PATCH /api/weather/config` |
| 副作用 | `app_settings` を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `lat` | 数か null | 任意 | ±90。null か空で消す |
| `lon` | 数か null | 任意 | ±180。同じ |

成功は `200 { ok: true }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `lat must be -90..90`、`lon must be -180..180` | 0 | 範囲の外 | 直す |
| 400 `lat or lon required` | 0 | どちらも無い | 入れる |

| 入力・状況 | 期待結果 |
|---|---|
| `{ lat: null, lon: null }` | 位置の記録を使う |

## weather.ensemble.make

| 項目 | 内容 |
|---|---|
| 目的 | 複数の予報を突き合わせ、時刻ごとの一致を見る |
| 口 | `GET /api/weather/ensemble`。チェーンは、同じ path の `POST` で始める |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 控えを 1 件残す。今の口は GET だが書き込む |
| `timeoutMs` | 20000。並列の予報の 15 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。控えは残る |
| `cancel` | `cooperative` |
| 同時に進める数 | 2。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `lat`、`lon` | 数か、数の文字列 (小数は文字列で書く) | 任意 | 「場所の決まり」のとおり |
| `label` | 文字列 | 任意 | 控えに付ける名前 |

### チェーンの形

```text
weather-ensemble
├─ collect                                       予報をまとめて聞く
│  └─ source × 使う予報の元の数 (上限 7、並列)   予報を聞く
└─ aggregate   after collect                     時刻ごとに数えて残す
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `source`。`key` は予報の元の名前 (`open-meteo-ecmwf` など) | - | 任意 | `points:整数` | `source-unavailable` (再試行可)。理由の文は `sources` に入る | 自分から、それぞれの予報の API | 0.5 秒、上限 15 秒 |
| `aggregate` | `collect` | 必須 | `snapshot_id:整数, answered:整数, failed:整数` | `no-source` (再試行可) | 自分 | 0.02 秒、上限 5 秒 |

- 深さは 3。単位の数は最大 10。
- 一つの元が失敗しても、ほかは止めない。全部が失敗したら `aggregate` を `no-source` で失敗にする。今の口は、全部が失敗しても `hours: []` で 200 を返し、空の控えを残す。

### 応答とエラー

成功の `data` は `snapshot_id, date, lat, lon, source, agreement_threshold, sources: { id, ok, error, points }[], hours, hours_all`。`hours` は今日のこれから、`hours_all` は届いた全部。緯度と経度、`agreement_threshold`、`hours` の `agreement`・`avgPop`・`maxPrecipMm` は、数の文字列。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `weather feature disabled` | 0 | 設定 `weather_enabled` が切れている | 設定で入れる |
| 400 `no location available` | 0 | 場所が分からない | 場所を設定する |
| 502 `ensemble failed: …` | 1 | 控えを残せないなど | 出し直す |
| `CHAIN_BUSY` | 1 | 同時の上限 | 待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 5 つの元がすぐ答える | `succeeded` の応答一つ |
| 一つが 5 秒かかる | 1 秒で `pending`。届いた元の結果が入っている |
| 一つが 401 | その `source` だけ `failed`、根は `succeeded` |
| 全部つながらない | `aggregate` と根が `failed`、控えは増えない |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 一番遅い元 (最大 9 秒) を待って答える。GET で書き込むので、読み直しただけで控えが増える |
| 今の相手 | `/ui/database/weather` |
| 変わること | 1 秒で答え、元ごとに届く。書き込む操作だと分かる口になる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## weather.ensemble.list

| 項目 | 内容 |
|---|---|
| 目的 | 突き合わせた控えを一覧する |
| 口 | `GET /api/weather/ensemble/snapshots` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` (query) | 数 | 任意 | 既定 30、1〜100 |

成功は `200 { snapshots: { id, fetched_at, date, lat, lon, label, agreement_threshold, sources, hours }[] }`。

| 入力・状況 | 期待結果 |
|---|---|
| 無い | `{ snapshots: [] }` |

## weather.ensemble.read

| 項目 | 内容 |
|---|---|
| 目的 | 控えを一つ見る |
| 口 | `GET /api/weather/ensemble/snapshot/{id}` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200` で、一覧の一つと同じ形。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 整数でない | 直す |
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 無い番号 | 404 |

## weather.target.resolve

| 項目 | 内容 |
|---|---|
| 目的 | 今日行きそうな場所を当てる |
| 口 | `GET /api/weather/targets`。チェーンは、同じ path の `POST` で始める |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 判定を 1 件残す ([blackbox.md](blackbox.md))。今の口は GET だが書き込む。登録した場所の名前と座標を LLM に渡す |
| 使う相手 | 今は呼ぶ所が無い (`weather.briefing.make` が中で使う) |
| `timeoutMs` | 65000。LLM の 60 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。判定は残る |
| `cancel` | `cooperative` |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
weather-targets
└─ places                    行きそうな場所を決める
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `places` | - | 必須 | `targets:{ name, lat, lon, kind, source?, rationale? }[]` | `judgement-failed` (決まりの出力の形が違うとき)。LLM が失敗したら、その曜日に一番よく居た場所にする | 自分。決まった規則が無ければ LLM (`weather_likely_place`) | 5 秒、上限 60 秒 |

- 深さは 2。単位の数は 2。
- 自宅はいつも入れる。自宅のほかに場所が無ければ、LLM を呼ばない。

### 応答とエラー

成功の `data` は `targets` (多くて 20 か所)。`lat` と `lon` は数の文字列。`kind` は `home` か `likely`。`source` は規則か LLM か、`rationale` は理由。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `weather feature disabled` | 0 | 設定 `weather_enabled` が切れている | 設定で入れる |
| `CHAIN_BUSY` | 1 | 判定の途中 | 待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 自宅だけを登録している | LLM を呼ばずに `succeeded` |
| LLM が 5 秒かかる | 1 秒で `pending`、その後 push |
| LLM が失敗する | `places` は `succeeded`。`rationale` に、暫定と分かる文 |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | LLM が終わるまで最大 60 秒答えない。`200 { targets }` |
| 今の相手 | なし |
| 変わること | 1 秒で答える |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## weather.briefing.make

| 項目 | 内容 |
|---|---|
| 目的 | 今日居そうな場所ごとに、雨が降るかを判定する |
| 口 | `GET /api/weather/briefing`。チェーンは、同じ path の `POST` で始める |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 場所ごとに控えと判定を残す。1 時間以内に作ったもの (朝の知らせも) があれば、それを返して何も残さない。今の口は GET だが、いつも作り直して書き込む |
| `timeoutMs` | 480000。場所を当てる 60 秒と、20 か所を 4 か所ずつ (予報 20 秒と LLM 60 秒) で 400 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。判定は残る |
| `cancel` | `cooperative` |
| 同時に進める数 | 1 (朝の知らせも数える)。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `force` | 真偽 | 任意 | 真なら、作ったばかりのものがあっても作り直す |

### チェーンの形

```text
weather-briefing
├─ places                                       行きそうな場所を決める
└─ place × 場所の数 (上限 20、並列 4)   after places
   ├─ ensemble                                  予報を突き合わせる (下は weather.ensemble.make の木)
   └─ judge       after ensemble                雨が降るかを判定する
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `places` | - | 必須 | `targets:{ name, lat, lon, kind, source?, rationale? }[]` | `judgement-failed` (決まりの出力の形が違うとき)。LLM が失敗したら、その曜日に一番よく居た場所にする | 自分。決まった規則が無ければ LLM (`weather_likely_place`) | 5 秒、上限 60 秒 |
| `place`。`key` は場所の名前 | `places` | 任意 | `entry` (下) | `child-failed` | 自分 | 6 秒、上限 80 秒 |
| `ensemble` (深さ 3) | - | 必須 | 子の `aggregate` にある | [`weather.ensemble.make`](#weatherensemblemake) と同じ | 自分 (`weather.ensemble.make`) | 1 秒、上限 20 秒 |
| `judge` (深さ 3) | `ensemble` | 必須 | なし。判定は `place` の `entry` にある | なし。LLM が失敗したら、予報の一致の割合で決める | 自分。決まった規則が無ければ LLM (`weather_rain_verify`) | 5 秒、上限 60 秒 |

- 深さは 4。単位の数は最大 242 (根 1、`places` 1、20 か所 × 12)。
- 一つの場所が失敗しても、ほかは止めない。どの場所も確かめられなければ、根は `no-source` (再試行可)。
- 予報の取れない場所は、判断せずに失敗にする (今の口は、予報の無いまま判断する)。朝の知らせも、その場所を外す。
- `willRain` は確率ではなく判定。画面は `source`、`status`、`rationale` を一緒に見せる。

### 応答とエラー

成功の `data` は `date, entries, anyRain, anyPending, failedPlaces:整数, madeAt:ISO の時刻, reused:真偽`。`popAtOnset` は数の文字列か null。`entries[]` は `place, kind, willRain, onsetHour, votesAtOnset, popAtOnset, source, status, rationale, decisionId, sourcesUsed, sourcesFailed`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `weather feature disabled` | 0 | 設定 `weather_enabled` が切れている | 設定で入れる |
| 502 `briefing failed: …` | 1 | 途中の失敗 | 出し直す |
| `CHAIN_BUSY` | 1 | 作っている途中 | 待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 場所を登録していない | `entries: []` で `succeeded` |
| 続けて 2 回頼む | 2 回目は `reused: true`。控えも判定も増えない |
| 2 か所で 12 秒かかる | 1 秒で `pending`、場所ごとに push |
| 一か所の予報が全部つながらない | その `place` だけ `failed`、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 場所を 1 か所ずつ、予報 9 秒と LLM 60 秒で順番に進め、全部終わるまで答えない (場所の数 × 69 秒 + 60 秒)。画面を開くたびに控えと判定が増える |
| 今の相手 | `/ui/database/weather` |
| 変わること | 1 秒で答え、場所ごとに届く。作ったばかりの結果を使い回す |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## weather.source.read

| 項目 | 内容 |
|---|---|
| 目的 | 突き合わせる予報の元と、朝の知らせの設定を読む |
| 口 | `GET /api/weather/sources` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { sources: { id, label, enabled, available }[], has_openweathermap_key, has_weatherapi_key, agreement_threshold, briefing: { enabled, hour, notifyWhenClear } }`。鍵の値は返さない。

| 入力・状況 | 期待結果 |
|---|---|
| 鍵の無い元 | `available: false` |

## weather.source.edit

| 項目 | 内容 |
|---|---|
| 目的 | 予報の元、鍵、朝の知らせの設定を変える |
| 口 | `PATCH /api/weather/sources` |
| 副作用 | `app_settings` を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `enabled` | 文字列の配列 | 任意 | 使う元の名前。知らない名前は捨てる |
| `openweathermap_api_key`、`weatherapi_api_key` | 文字列 | 任意 | 空で消す |
| `agreement_threshold` | 数 | 任意 | 使うときに 0〜1 に寄せる |
| `briefing_hour` | 数 | 任意 | 使うときに 0〜23 に寄せる |
| `briefing_enabled`、`notify_when_clear` | 真偽 | 任意 |  |

成功は `200 { ok: true }`。型の違う項目は無視する。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `nothing to update` | 0 | 使える項目が無い | 直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ enabled: [] }` | どの元も使わない |
