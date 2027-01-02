# プロセスごとの通信 (`packet-processes`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#packet-processes`

必須パーツ:

- `packet-process-list`: どのアプリが通信しているかを見ます。

## 読む

### `packets.processes`

プロセスごとの通信。段は `read`。使うパーツ: `packet-process-list`

今の口: `GET /api/packet-monitor/processes`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `since_minutes` | 整数 | 任意 | `{$state.minutes\|num}` |
| `top_n` | 整数 | 任意 | `200` |
| `per_proc_top` | 整数 | 任意 | `50` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `generated_at` | ISO 8601 の時刻 | 必ず |
| `processes[].inbound` | 並び | 必ず |
| `processes[].outbound` | 並び | 必ず |
| `processes[].paths` | 文字の並び | 必ず |
| `processes[].process` | 文字 | 必ず |
| `processes[].total_count` | 整数 | 必ず |
| `reason` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「この期間の接続はありません。」

since_minutes は 1 から 60。source は sysmon か、いまの接続。

## 移る先

`#endpoints`、`#packet-process`、`#packet-processes`、`#packets`、`#settings-doc`
