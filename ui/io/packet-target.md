# 通信の相手 (`packet-target`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#packet-target`

受け取る値 (`#packet-target?名前=値`): `key`、`side` (初めは out)、`minutes`

必須パーツ:

- `packet-target`: 相手が何かを確かめ、知っている相手として登録します。

## 読む

### `packets.summary`

この PC が、どことどれだけ通信したか。段は `read`。使うパーツ: `packet-target`

今の口: `GET /api/packet-monitor/summary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `top_n` | 整数 | 任意 | `200` |
| `since_minutes` | 整数 | 任意 | `{$props.minutes\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `adapters[].adapter` | 文字 | 無い時がある |
| `adapters[].adapter_index` | 整数 | 必ず |
| `adapters[].alias` | 文字 | 無い時がある |
| `adapters[].inbound[].friendly_name` | 文字 (空あり) | 無い時がある |
| `adapters[].inbound[].key` | 文字 | 必ず |
| `adapters[].inbound[].registered` | 真偽 | 必ず |
| `adapters[].inbound[].remote_name` | 文字 | 必ず |
| `adapters[].inbound[].remotes` | 並び | 必ず |
| `adapters[].inbound[].remotes[].count` | 整数 | 必ず |
| `adapters[].inbound[].remotes[].proto` | 文字 | 必ず |
| `adapters[].inbound[].remotes[].remote_ip` | 文字 | 必ず |
| `adapters[].inbound[].remotes[].remote_port` | 形の決まらない値 | 必ず |
| `adapters[].inbound[].total_count` | 整数 | 必ず |
| `adapters[].inbound[].unique_ips` | 整数 | 必ず |
| `adapters[].outbound[].derived_from_ptr` | 真偽 | 必ず |
| `adapters[].outbound[].friendly_name` | 文字 (空あり) | 無い時がある |
| `adapters[].outbound[].hint` | 文字 | 必ず |
| `adapters[].outbound[].key` | 文字 | 必ず |
| `adapters[].outbound[].processes` | 並び | 無い時がある |
| `adapters[].outbound[].processes[].count` | 整数 | 無い時がある |
| `adapters[].outbound[].processes[].name` | 文字 | 無い時がある |
| `adapters[].outbound[].registered` | 真偽 | 必ず |
| `adapters[].outbound[].remotes` | 並び | 必ず |
| `adapters[].outbound[].remotes[].count` | 整数 | 必ず |
| `adapters[].outbound[].remotes[].proto` | 文字 | 必ず |
| `adapters[].outbound[].remotes[].remote_ip` | 文字 | 必ず |
| `adapters[].outbound[].remotes[].remote_port` | 形の決まらない値 | 必ず |
| `adapters[].outbound[].total_count` | 整数 | 必ず |
| `adapters[].outbound[].unique_ips` | 整数 | 必ず |
| `available` | 真偽 | 必ず |
| `reason` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「この差し込み口では、通信していません。」、「記録はありません。」、「分かりません。」

top_n は 200 まで。since_minutes を渡さなければ、記録の全部を数える。

## 行う

### `endpoints.remove`

登録した宛先を消す。段は `human`。行う前に確かめる。使うパーツ: `packet-target-view`

今の口: `DELETE /api/packet-monitor/registered/{key}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `key` | 文字 | 必須 | `{$props.one.key}` |

答えの中身は使わない。行えたかどうかだけを見る。

### `endpoints.add`

通信の宛先を、知っている相手として登録する。段は `write`。使うパーツ: `packet-target-view`

今の口: `POST /api/packet-monitor/registered`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `note` | 文字 | 任意 | 入力欄「メモ」、`{$result.name}` |
| `key` | 文字 | 必須 | `{$props.one.key}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `key is required`: 通信の相手が選ばれていません。一覧から開き直してください。

### `packets.identify-target`

相手が何のサービスかを、AI に聞く。段は `write`。使うパーツ: `packet-target-view`

今の口: `POST /api/packet-monitor/identify-with-ai`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `target` | 文字 | 必須 | `{$props.one.key}` |
| `remotes` | 並び | 任意 | `{$props.one.remotes}` |
| `hint` | 文字 | 任意 | `{$props.hint}` |
| `ptr` | 文字 | 任意 | `{$props.ptr}` |
| `processes` | 並び | 任意 | `{$props.processes}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `confidence` | 数 | 必ず |
| `name` | 文字 | 必ず |
| `reasoning` | 文字 | 必ず |

断り:

- `target is required`: 相手の番地かホスト名を入れてください。

画面の口が、processes から名前だけを抜いて、文字の並びで渡す。分からない時は name が Unknown。何も残さない。

### `packets.inspect`

いま流れている通信の中身を、数秒だけ取って見る。段は `human`。行う前に確かめる。使うパーツ: `packet-target-view`

今の口: `POST /api/packet-monitor/inspect`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `target` | 文字 | 必須 | 入力欄「相手」 |
| `max_seconds` | 整数 | 任意 | 入力欄「取る長さ (秒)」 |
| `max_packets` | 整数 | 任意 | 入力欄「取る数」 |
| `adapter_index` | 整数 | 必須 | `{$props.adapter}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `cached` | 真偽 | 必ず |
| `item.error` | 文字 (空あり) | 無い時がある |
| `item.finished_at` | ISO 8601 の時刻 | 必ず |
| `item.packets` | 整数 | 必ず |
| `item.target` | 文字 | 必ず |
| `item.text` | 文字 | 必ず |

断り:

- `target is required`: 相手の番地かホスト名を入れてください。
- `target must be a valid IPv4 / IPv6 address or RFC 1035 hostname`: 相手は、番地かホスト名の形で入れてください。
- `adapter_index must be a number`: 差し込み口が正しくありません。画面を開き直してください。

外の道具 (tshark) を動かす。動かせなかった時も 200 で、理由は item の error にある。見た物は残さない。

## 移る先

`#packets`
