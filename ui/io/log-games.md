# ゲーム (`log-games`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

その日に遊んだゲームと、Steam の控えです。

開く所: `#log-games`

受け取る値 (`#log-games?名前=値`): `date`

必須パーツ:

- `log-games`: どれだけ遊んだかを見るためです。

## 読む

### `log-days.show`

ログで見る日の前後と、選べる日。段は `read`。使うパーツ: `log-day-pick`

**Memoria (C++) に、まだ口が無い。** 今は C++ の画面 (ui/parts.cpp の day_bar) が、前の日、次の日、今日を計算している。宣言では日付を計算できない。 想定する口: `GET /api/worklog/days`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `days` | 並び | 必ず |
| `days[].date` | 文字 | 必ず |
| `days[].label` | 文字 | 必ず |
| `label` | 文字 | 必ず |
| `next` | 文字 (空あり) | 無い時がある |
| `previous` | 文字 | 必ず |

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。

label は「2026/1/5 (月)」。days は、見ている日から前へ 30 日と、今日までの 7 日。next は、今日を見ている時は空。

### `log-sampling.show`

アプリと Steam の記録を取っているかと、Steam につなぐ設定。段は `read`。使うパーツ: `log-games`、`log-steam`

今の口: `GET /api/activity/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `app_sampling` | 真偽 | 必ず |
| `steam_api_key_set` | 真偽 | 必ず |
| `steam_enabled` | 真偽 | 必ず |

鍵の値は返らない。

### `log-games.list`

その日に遊んだゲーム。段は `read`。使うパーツ: `log-games`

今の口: `GET /api/activity/games`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].detail` | 文字 | 必ず |
| `items[].duration_min` | 数 | 無い時がある |
| `items[].occurred_at` | 文字 | 必ず |
| `items[].source` | `steam` `app` | 必ず |
| `items[].title` | 文字 | 必ず |

1 件も無い時: 「この日のゲームの記録はありません。」

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。口は date が無いと UTC の今日を使い、日本では朝 9 時まで前の日になるので、必ず入れて渡す。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

### `log-steam.list`

Steam で最近遊んだゲーム。段は `read`。使うパーツ: `log-steam`

今の口: `GET /api/activity/steam/recent`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].appid` | 整数 | 必ず |
| `items[].name` | 文字 | 必ず |
| `items[].playtime_2weeks_min` | 整数 (空あり) | 無い時がある |
| `items[].playtime_forever_min` | 整数 (空あり) | 無い時がある |

1 件も無い時: 「まだ記録がありません。「いま取る」を押すと、すぐに取ります。」

この 2 週間に長く遊んだ順に、50 件まで。

## 行う

### `log-steam.sample`

Steam から、遊んだ時間をいま取る。段は `write`。使うパーツ: `log-steam`

今の口: `POST /api/activity/steam/sample-now`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `count` | 整数 | 必ず |
| `error` | 文字 | 無い時がある |

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

取れなかった時も 200 で、error に理由が入る。

### `log-steam.resolve`

名前の分からないゲームを、Steam のストアで調べる。段は `write`。使うパーツ: `log-steam`

今の口: `POST /api/activity/steam/resolve-now`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `errors` | 整数 | 必ず |
| `notFound` | 整数 | 必ず |
| `resolved` | 整数 | 必ず |

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

## 移る先

`#hub-worklog`、`#log-games`、`#settings-ai`
