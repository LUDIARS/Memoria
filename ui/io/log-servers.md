# サーバの稼働 (`log-servers`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

Memoria が動いていた時と、止まっていた時です。

開く所: `#log-servers`

受け取る値 (`#log-servers?名前=値`): `date`

必須パーツ:

- `log-server-events`: 記録の抜けが、止まっていたせいかを確かめるためです。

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

### `log-uptime.show`

サーバがいま動いている印。段は `read`。使うパーツ: `log-uptime`

今の口: `GET /api/uptime`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `heartbeat` | 組 (空あり) | 無い時がある |
| `heartbeat.last_heartbeat_at` | ISO 8601 の時刻 | 無い時がある |
| `heartbeat.server_started_at` | ISO 8601 の時刻 | 無い時がある |

### `log-server-events.list`

サーバの起動と停止。段は `read`。使うパーツ: `log-server-events`

今の口: `GET /api/worklog/server-events`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].duration_ms` | 整数 (空あり) | 無い時がある |
| `items[].ended_at` | ISO 8601 の時刻 (空あり) | 無い時がある |
| `items[].id` | 整数 | 必ず |
| `items[].occurred_at` | ISO 8601 の時刻 | 必ず |
| `items[].type` | `start` `stop` `downtime` `restart` | 必ず |

1 件も無い時: 「この日の起動や停止はありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。

## 移る先

`#hub-worklog`、`#log-servers`
