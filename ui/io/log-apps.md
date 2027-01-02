# アプリの時間 (`log-apps`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

その日に PC で使ったアプリと、仕事の時間です。

開く所: `#log-apps`

受け取る値 (`#log-apps?名前=値`): `date`

必須パーツ:

- `log-app-times`: 何に時間を使ったかを振り返るためです。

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

アプリと Steam の記録を取っているかと、Steam につなぐ設定。段は `read`。使うパーツ: `log-app-times`

今の口: `GET /api/activity/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `app_sample_sec` | 数 | 必ず |
| `app_sampling` | 真偽 | 必ず |

鍵の値は返らない。

### `log-app-times.list`

アプリごとと、種類ごとの、使った時間 (分)段は `read`。使うパーツ: `log-app-times`

**Memoria (C++) に、まだ口が無い。** 今の口 (/api/activity/apps と /api/activity/work-time) は秒で返し、C++ の画面 (ui/worklog/app_usage_view.cpp) が分に直し、回数を足している。 想定する口: `GET /api/activity/app-times`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `apps[].minutes` | 整数 | 必ず |
| `apps[].name` | 文字 (空あり) | 無い時がある |
| `apps[].process_name` | 文字 | 必ず |
| `apps[].samples` | 整数 | 必ず |
| `by_kind[].kind` | 文字 | 必ず |
| `by_kind[].minutes` | 整数 | 必ず |
| `samples` | 整数 | 必ず |
| `work_minutes` | 整数 | 必ず |

1 件も無い時: 「この日の記録はまだありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。by_kind は時間の長い順。

## 移る先

`#apps`、`#hub-worklog`、`#log-apps`、`#settings-ai`
