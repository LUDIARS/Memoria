# 天気 (`weather`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

今日の天気と、行く先の雨を確かめます。

開く所: `#weather`

必須パーツ:

- `weather-today`: 出かける前に、天気を見るためです。
- `weather-rain`: 傘が要るかを、行く所ごとに決めるためです。

## 読む

### `weather.today`

今日の天気。段は `read`。使うパーツ: `weather-today`

今の口: `GET /api/weather/today`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `fetched_at` | 時刻 (ミリ秒) | 必ず |
| `source` | `cache` `gps` `fixed` `query` | 無い時がある |
| `summary` | 組 | 必ず |
| `summary.icon` | 文字 | 必ず |
| `summary.is_raining_now` | 真偽 | 必ず |
| `summary.label` | 文字 | 必ず |
| `summary.next_rain_start` | 文字 (空あり) | 無い時がある |
| `summary.precipitation_sum` | 数 (空あり) | 無い時がある |
| `summary.temp_max` | 数 (空あり) | 無い時がある |
| `summary.temp_min` | 数 (空あり) | 無い時がある |

断り:

- `weather feature disabled`: 天気の機能を切ってあります。プライバシーの設定で入れてください。
- `no location available — set ?lat= & lon=, weather.fixed_lat/lon, or enable GPS`: どこの天気を見るかが決まっていません。「場所と予報サイト」で場所を決めてください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

30 分以内に取った物があれば、それを返す。next_rain_start は、その場所の時間帯の「2026-01-02T14:00」。取れない時の語は「fetch failed: 理由」。

### `weather.coming-hours`

これから 12 時間の、時刻ごとの天気。段は `read`。使うパーツ: `weather-hours`

**Memoria (C++) に、まだ口が無い。** 今の口は、時刻、気温、降水確率、天気の番号を、別々の長い並びで返す。1 時間ずつにまとめるのと番号を絵にするのは、C++ の画面 (ui/weather/today_view.cpp) がしている。 想定する口: `GET /api/weather/today/hours`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `hours[].icon` | 文字 | 必ず |
| `hours[].rain_chance` | 数 (空あり) | 無い時がある |
| `hours[].temperature` | 数 (空あり) | 無い時がある |
| `hours[].time` | 文字 | 必ず |

1 件も無い時: 「これからの予報はありません。」

断り:

- `weather feature disabled`: 天気の機能を切ってあります。プライバシーの設定で入れてください。
- `no location available — set ?lat= & lon=, weather.fixed_lat/lon, or enable GPS`: どこの天気を見るかが決まっていません。「場所と予報サイト」で場所を決めてください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

time は今日の天気と同じ書き方。いまの時間の分は、30 分を過ぎるまで入れる。

### `weather-decisions.list`

AI とルールの判断のうち、確かめ待ちの物。段は `read`。使うパーツ: `weather-decisions`

今の口: `GET /api/blackbox/decisions`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 任意 | `20` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].createdAt` | 文字 | 必ず |
| `items[].domain` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].rationale` | 文字 | 必ず |

1 件も無い時: 「確かめを待っている判断はありません。」

雨のほかの判断も入る。

## 行う

### `weather.refresh`

今日の天気を、いま取り直す。段は `write`。使うパーツ: `weather-today`

今の口: `GET /api/weather/today?force=1`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `weather feature disabled`: 天気の機能を切ってあります。プライバシーの設定で入れてください。
- `no location available — set ?lat= & lon=, weather.fixed_lat/lon, or enable GPS`: どこの天気を見るかが決まっていません。「場所と予報サイト」で場所を決めてください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

GET だが、外の予報を取りに行き、控えを残すので、押した時だけ行う。

### `weather.check-rain`

自宅と、その曜日によく行く場所の雨を、いくつもの予報で確かめる。段は `write`。使うパーツ: `weather-rain`

今の口: `GET /api/weather/briefing`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `anyRain` | 真偽 | 必ず |
| `entries[].onsetHour` | 文字 (空あり) | 無い時がある |
| `entries[].place` | 文字 | 必ず |
| `entries[].popAtOnset` | 数 (空あり) | 無い時がある |
| `entries[].rationale` | 文字 | 必ず |
| `entries[].source` | `rule` `llm` | 必ず |
| `entries[].sourcesFailed` | 整数 | 必ず |
| `entries[].sourcesUsed` | 整数 | 必ず |
| `entries[].status` | `pending_review` `auto` | 必ず |
| `entries[].votesAtOnset.rain` | 整数 | 無い時がある |
| `entries[].votesAtOnset.total` | 整数 | 無い時がある |
| `entries[].willRain` | 真偽 | 無い時がある |

断り:

- `weather feature disabled`: 天気の機能を切ってあります。プライバシーの設定で入れてください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

GET だが、AI に聞く事があり、判断の控えも残すので、押した時だけ行う。失敗の語は「briefing failed: 理由」。

### `weather.compare`

全部の予報サイトの、時間ごとの雨を並べて記録に残す。段は `write`。使うパーツ: `weather-compare`

今の口: `GET /api/weather/ensemble`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `hours[].avgPop` | 数 (空あり) | 無い時がある |
| `hours[].hour` | 文字 | 必ず |
| `hours[].maxPrecipMm` | 数 (空あり) | 無い時がある |
| `hours[].votesRain` | 整数 | 必ず |
| `hours[].votesTotal` | 整数 | 必ず |
| `sources[].error` | 文字 (空あり) | 無い時がある |
| `sources[].id` | 文字 | 必ず |
| `sources[].ok` | 真偽 | 必ず |

断り:

- `weather feature disabled`: 天気の機能を切ってあります。プライバシーの設定で入れてください。
- `no location available`: どこの天気を見るかが決まっていません。「場所と予報サイト」で場所を決めてください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

GET だが、記録を 1 件残すので、押した時だけ行う。失敗の語は「ensemble failed: 理由」。

### `weather-decisions.judge`

判断が合っていたかを記録し、ルールを育てる。段は `write`。行う前に確かめる。使うパーツ: `weather-decisions`

今の口: `POST /api/blackbox/decisions/{id}/verdict`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |
| `verdict` | `ok` `ng` | 必須 | `ok`、`ng` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `verdict must be 'ok' or 'ng'`: 「合っている」か「違う」で答えてください。
- `decision not found`: この判断は、もうありません。
- `the opposite verdict is already given`: もう逆の答えが記録されています。

1 度答えると、逆の答えには変えられない。

## 移る先

`#hub-database`、`#weather-settings`
