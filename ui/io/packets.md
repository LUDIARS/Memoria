# 通信の記録 (`packets`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

この PC が、どことどれだけ通信したかを見ます。Memoria は記録を読むだけで、取り始めたり止めたりはしません。

開く所: `#packets`

必須パーツ:

- `packet-traffic`: この PC が、見慣れない相手とつながっていないかを見ます。

## 読む

### `packets.summary`

この PC が、どことどれだけ通信したか。段は `read`。使うパーツ: `packet-traffic`

今の口: `GET /api/packet-monitor/summary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `top_n` | 整数 | 任意 | `200` |
| `since_minutes` | 整数 | 任意 | `{$state.minutes\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `adapters` | 並び | 必ず |
| `adapters[].adapter` | 文字 | 無い時がある |
| `adapters[].adapter_index` | 整数 | 必ず |
| `adapters[].alias` | 文字 | 無い時がある |
| `adapters[].inbound[].friendly_name` | 文字 (空あり) | 無い時がある |
| `adapters[].inbound[].is_localhost` | 真偽 | 必ず |
| `adapters[].inbound[].key` | 文字 | 必ず |
| `adapters[].inbound[].registered` | 真偽 | 必ず |
| `adapters[].inbound[].total_count` | 整数 | 必ず |
| `adapters[].inbound[].unique_ips` | 整数 | 必ず |
| `adapters[].local_ips` | 文字の並び | 必ず |
| `adapters[].outbound[].friendly_name` | 文字 (空あり) | 無い時がある |
| `adapters[].outbound[].is_localhost` | 真偽 | 必ず |
| `adapters[].outbound[].key` | 文字 | 必ず |
| `adapters[].outbound[].registered` | 真偽 | 必ず |
| `adapters[].outbound[].total_count` | 整数 | 必ず |
| `adapters[].outbound[].unique_ips` | 整数 | 必ず |
| `adapters[].packet_counts.inbound` | 整数 | 必ず |
| `adapters[].packet_counts.off_adapter` | 整数 | 必ず |
| `adapters[].packet_counts.outbound` | 整数 | 必ず |
| `adapters[].packet_counts.self_loop` | 整数 | 必ず |
| `available` | 真偽 | 必ず |
| `generated_at` | ISO 8601 の時刻 | 必ず |
| `reason` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「記録のある差し込み口がありません。」、「当てはまる相手はありません。」

top_n は 200 まで。since_minutes を渡さなければ、記録の全部を数える。

## 移る先

`#endpoints`、`#packet-processes`、`#packet-target`、`#packets`、`#settings-doc`
