# ログ (`hub-worklog`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

1 日の動きを、いろいろな見方で振り返る入口です。

開く所: `#hub-worklog`、メニューにある

受け取る値 (`#hub-worklog?名前=値`): `date`

必須パーツ:

- `log-day-pick`: ここで日を選ぶと、どの画面も同じ日で開きます。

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

## 移る先

`#cards`、`#hub-worklog`、`#log-apps`、`#log-browsing`、`#log-commits`、`#log-digs`、`#log-errors`、`#log-games`、`#log-prompts`、`#log-research`、`#log-servers`、`#receipts`、`#spending`、`#throughput`、`#tracks`
