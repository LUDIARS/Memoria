# 調べもの (`log-digs`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

その日にディグで調べた事です。

開く所: `#log-digs`

受け取る値 (`#log-digs?名前=値`): `date`

必須パーツ:

- `log-digs`: 調べた答えを、もう一度読むためです。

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

- `invalid date`: 日付が正しくありません。

label は「2026/1/5 (月)」。days は、見ている日から前へ 30 日と、今日までの 7 日。next は、今日を見ている時は空。

### `log-digs.list`

その日の調べもの。段は `read`。使うパーツ: `log-digs`

今の口: `GET /api/diary/{date}/digs`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |
| `limit` | 整数 | 任意 | `200` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].created_at` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].query` | 文字 | 必ず |
| `items[].source_count` | 整数 | 必ず |
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].summary` | 文字 (空あり) | 無い時がある |
| `total` | 整数 | 必ず |

1 件も無い時: 「この日の調べものはありません。」

断り:

- `invalid date`: 日付が正しくありません。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

## 移る先

`#hub-worklog`、`#log-digs`、`/ui/dig?open={id}`
